/*
 * test_ehci.c - the kernel-free parts of rdcuehci.sys's host of rdc-usb-core
 * (src/wdm/ehci/rdcu_ehci_pure.c; design record 0015, section
 * 3.3): which PCI functions the core may see, what a function kept from it
 * answers, the millisecond clock from the tick count, and the search for
 * an FDO's own function (record 0015, section 5.4.12), and the controller
 * FDO's power path (section 5.4.13: the device state for each system state,
 * the action for each request, the one owner of PoStartNextPowerIrp per
 * path, every row of the failure table, the D0 gate, the configuration
 * header, the restart's steps, the power management capability), and the
 * settings answered the core (RdcUsbHubMultiTt among them; rdc-usb-core
 * record 0046, section 13.4); the pure parts of design record 0052's
 * step 1 (a UHCI's, an OHCI's and an EHCI's register window, the gate by
 * window and kind, the ports the core may reach, the start's window); and of
 * its device layer (design record 0016): the ids of a hub's and a
 * composite's devnode, whose child a devnode is, and the composite split,
 * instance ids and
 * interface check it takes from rdcuxhci.sys (xhci_func.c and xhci_xport.c,
 * linked from the
 * core's src/xhci as the driver builds it); and the pure parts of
 * its user-mode door (design record 0020, section 9): the route of each
 * code on each door, the two-call name, the node, connection and
 * capabilities answers, the descriptor request's plan and route, and the
 * forwarded request's ownership driven through every order of its events,
 * and, read from the sources as they stand, that the door takes the system
 * DriverEntry read rather than asking the kernel itself; and which kernel
 * DriverEntry takes from the platform answer, the load refused when it is
 * unsure, with no WDM version asked in the image's own files (design record
 * 0025, section 9.3); and the host of the host contract's start, strings,
 * speeds and statuses (rdc-usb-core design record 0056, step 9).
 * A test of this repository's own.
 *
 * C89, built by tests/run-host-tests.ps1.
 */

#include "rdcuclock.h"
#include "rdcuhost.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "../ehci/rdcu_ehci_pure.h"
#include "../include/xhci_func.h"
#include "../include/xhci_xport.h"
#include "test_harness.h"

typedef struct {
    RDCU_EHCI_U32 Header;
    RDCU_EHCI_U32 Descriptors[6];
    unsigned HeaderReads, DescriptorReads;
} PROBE_WINDOW;

static RDCU_EHCI_U32 probe_read(void *window, RDCU_EHCI_U32 offset)
{
    PROBE_WINDOW *w = (PROBE_WINDOW *)window;

    if (offset == 0) {
        w->HeaderReads++;
        return w->Header;
    }
    CHECK(offset == 0x48 && w->HeaderReads == 1, "OHCI descriptor read after revision");
    if (w->DescriptorReads >= sizeof(w->Descriptors) / sizeof(w->Descriptors[0])) {
        CHECK(0, "too many descriptor reads");
        return 0;
    }
    return w->Descriptors[w->DescriptorReads++];
}

/* A window of dwords. Second, when not 0, replaces the capability dword
   at Changes in its every other read; Bad the dword at Changes in as many
   of its first reads. */
typedef struct {
    RDCU_EHCI_U32 Dword[256];
    RDCU_EHCI_U32 Length, Changes, Second;
    unsigned Bad;
    unsigned Reads[256];
} EHCI_WINDOW;

static RDCU_EHCI_U32 ehci_read(void *window, RDCU_EHCI_U32 offset)
{
    EHCI_WINDOW *w = (EHCI_WINDOW *)window;
    RDCU_EHCI_U32 i = offset / 4;

    CHECK((offset & 3) == 0 && offset + 4 <= w->Length, "EHCI read inside the window, a whole dword");
    if ((offset & 3) != 0 || offset + 4 > w->Length || i >= 256) {
        return 0xFFFFFFFFUL;
    }
    w->Reads[i]++;
    if (w->Second != 0 && i == w->Changes && (w->Reads[i] & 1) == 0) {
        return w->Second;
    }
    if (i == w->Changes && w->Reads[i] <= w->Bad) {
        return 0xFFFFFFFFUL;
    }
    return w->Dword[i];
}

/* A halted controller of 6 ports, its operational registers at Op. */
static void ehci_window(EHCI_WINDOW *w, RDCU_EHCI_U32 op, RDCU_EHCI_U32 length)
{
    memset(w, 0, sizeof(*w));
    w->Length = length;
    w->Dword[0] = 0x01000000UL | op;
    w->Dword[1] = 0x00103206UL;
    w->Dword[2] = 0x00006871UL;
    w->Dword[op / 4] = 0x00080000UL;
    w->Dword[op / 4 + 1] = 0x00001000UL;
}

static int ehci_probe(EHCI_WINDOW *w, RDCU_EHCI_U32 *report)
{
    *report = 0x5A5A5A5AUL;
    return RdcuEhciProbeWindow(RDCU_EHCI_HC_EHCI, 0, w, w->Length, ehci_read, report);
}

/* Issue 0122: another device's registers behind the controller's address. */
static void test_ehci_window(void)
{
    static const RDCU_EHCI_U32 lengths[] = { 0x10, 0x20, 0x0C, 0xFC };
    static const struct { RDCU_EHCI_U32 Index, Value; const char *What; } bad[] = {
        { 0, 0x0100BA20UL, "a nonzero reserved byte at 01h" },
        { 0, 0x01000021UL, "CAPLENGTH not a multiple of four" },
        { 1, 0x00003A2BUL, "a thermal trip point read as HCSPARAMS" },
        { 1, 0x00103200UL, "HCSPARAMS with no port" },
        { 1, 0x00103246UL, "HCSPARAMS reserved bit 6" },
        { 1, 0x00183206UL, "HCSPARAMS reserved bit 19" },
        { 1, 0xFFFFFFFFUL, "HCSPARAMS all ones" },
        { 2, 0xFFFFFFFFUL, "HCCPARAMS all ones" },
        { 9, 0xFFFFFFFFUL, "USBSTS all ones" },
        { 11, 0x00004000UL, "FRINDEX above 13 bits" },
        { 24, 0xFFFFFFFFUL, "CONFIGFLAG all ones" }
    };
    EHCI_WINDOW w;
    RDCU_EHCI_U32 report, i;

    for (i = 0; i < sizeof(lengths) / sizeof(lengths[0]); i++) {
        ehci_window(&w, lengths[i], 0x400);
        CHECK(ehci_probe(&w, &report), "EHCI window accepted, halted");
        w.Dword[lengths[i] / 4 + 1] = 0x0000A008UL;
        w.Dword[lengths[i] / 4 + 3] = 0x00003FFFUL;
        w.Dword[lengths[i] / 4 + 16] = 1;
        CHECK(ehci_probe(&w, &report), "EHCI window accepted, running under the firmware");
    }
    /* N_PTT and N_TT of an embedded translator, bits 27:20 */
    ehci_window(&w, 0x40, 0x400);
    w.Dword[1] = 0x01110011UL;
    CHECK(ehci_probe(&w, &report), "EHCI window with an embedded translator accepted");
    /* PORTSC(6) ends at 7Ch for CAPLENGTH 20h */
    ehci_window(&w, 0x20, 0x7C);
    CHECK(ehci_probe(&w, &report), "EHCI window that just holds its ports");
    ehci_window(&w, 0x20, 0x78);
    CHECK(!ehci_probe(&w, &report), "EHCI window one port short");
    CHECK_EQ(report, 0, "short EHCI window detail");
    ehci_window(&w, 0x20, 8);
    CHECK(!ehci_probe(&w, &report), "EHCI window without HCCPARAMS");

    for (i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        ehci_window(&w, 0x20, 0x400);
        w.Dword[bad[i].Index] = bad[i].Value;
        CHECK(!ehci_probe(&w, &report), bad[i].What);
        CHECK_EQ(report, bad[i].Value, bad[i].What);
    }
    for (i = 0; i < 3; i++) {
        ehci_window(&w, 0x20, 0x400);
        w.Changes = i;
        w.Second = w.Dword[i] ^ 0x100UL;
        CHECK(!ehci_probe(&w, &report), "a capability register that changes");
        CHECK_EQ(report, w.Second, "the changed value reported");
    }
    /* The report's port register, each status it had: nothing past the
       port register is read. */
    for (i = 0; i < 3; i++) {
        static const RDCU_EHCI_U32 status[] = { 0x81002000UL, 0, 0x1000 };

        ehci_window(&w, 0x20, 0x400);
        w.Dword[1] = 0x00003A2BUL;
        w.Dword[9] = status[i];
        CHECK(!ehci_probe(&w, &report), "11 ports, 3 companions and reserved bit 5");
        CHECK_EQ(report, 0x00003A2BUL, "the port register reported");
        CHECK_EQ(w.Reads[2] + w.Reads[8] + w.Reads[9], 0, "nothing past it read");
    }
    /* reserved bits no system judges */
    ehci_window(&w, 0x20, 0x400);
    w.Dword[24] = 0x80000002UL;
    CHECK(ehci_probe(&w, &report), "CONFIGFLAG with reserved bits set");
    /* a read that went wrong, up to three times */
    for (i = 0; i < 25; i++) {
        if (i > 2 && i != 9 && i != 11 && i != 24) {
            continue;
        }
        ehci_window(&w, 0x20, 0x400);
        w.Changes = i;
        w.Bad = 3;
        CHECK(ehci_probe(&w, &report), "the fourth check answers");
        ehci_window(&w, 0x20, 0x400);
        w.Changes = i;
        w.Bad = 4;
        CHECK(!ehci_probe(&w, &report), "there is no fifth");
    }
}

static void test_window_probe(void)
{
    static const struct {
        RDCU_EHCI_U32 Type, PciId, Length, Header, Descriptors[6], Report;
        unsigned HeaderReads, DescriptorReads;
        int Accept;
    } cases[] = {
        /* POTPGT 4 and 63, with only the device or vendor matching. */
        { RDCU_EHCI_HC_OHCI, 0x740C1234UL, 0x4C, 0x110, { 0x04000004UL }, 0, 1, 1, 1 },
        { RDCU_EHCI_HC_OHCI, 0x740D1022UL, 0x4C, 0x10, { 0x3F00000FUL }, 0, 1, 1, 1 },
        { RDCU_EHCI_HC_OHCI, 0x740C1022UL, 0x4C, 0x10, { 0x80000004UL, 4 }, 0, 1, 2, 1 },
        /* The AMD-756 mask also differs in bits 23:20. */
        { RDCU_EHCI_HC_OHCI, 0x740C1022UL, 0x4C, 0x10, { 0x00800004UL }, 0, 1, 1, 1 },
        { RDCU_EHCI_HC_OHCI, 0, 0x4C, 0x10, { 0, 16, 0x2001, 0x00800002UL, 15 }, 0, 1, 5, 1 },
        { RDCU_EHCI_HC_OHCI, 0, 0x4C, 0x10,
          { 0x2001, 0x00800002UL, 0x2001, 0x00800002UL, 0x00800002UL, 3 }, 0x48000002UL, 1, 5, 0 },
        { RDCU_EHCI_HC_OHCI, 0x740C1022UL, 0x4C, 0x10,
          { 0x80000004UL, 0x2001, 0x04000002UL, 0x2001, 0xFFFFFFFFUL, 3 }, 0x480000FFUL, 1, 5, 0 },
        { RDCU_EHCI_HC_OHCI, 0, 0x4C, 0xC0010010UL, { 1 }, 0xC0010010UL, 1, 0, 0 },
        { RDCU_EHCI_HC_OHCI, 0, 0x4B, 0x10, { 1 }, 0, 1, 0, 0 },
        { RDCU_EHCI_HC_OHCI, 0, 3, 0x10, { 1 }, 0, 0, 0, 0 },
        { RDCU_EHCI_HC_EHCI, 0, 4, 0x0100000CUL, { 0 }, 0, 4, 0, 0 },
        { RDCU_EHCI_HC_EHCI, 0, 4, 0x10, { 1 }, 0x10, 4, 0, 0 },
        { RDCU_EHCI_HC_EHCI, 0, 3, 0x0100000CUL, { 0 }, 0, 0, 0, 0 }
    };
    PROBE_WINDOW window;
    RDCU_EHCI_U32 report;
    unsigned i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        window.Header = cases[i].Header;
        memcpy(window.Descriptors, cases[i].Descriptors, sizeof(window.Descriptors));
        window.HeaderReads = window.DescriptorReads = 0;
        report = 0xFFFFFFFFUL;
        CHECK_EQ(RdcuEhciProbeWindow(cases[i].Type, cases[i].PciId, &window, cases[i].Length,
                                    probe_read, &report), cases[i].Accept, "window probe verdict");
        CHECK_EQ(window.HeaderReads, cases[i].HeaderReads, "probe header read count");
        CHECK_EQ(window.DescriptorReads, cases[i].DescriptorReads, "probe descriptor read count");
        if (!cases[i].Accept) {
            CHECK_EQ(report, cases[i].Report, "window probe failure detail");
        }
    }

    CHECK(RdcuEhciOhciRevisionOk(0x10UL), "OHCI revision 1.0");
    CHECK(RdcuEhciOhciRevisionOk(0x110UL), "OHCI revision with the Legacy bit");
    CHECK(!RdcuEhciOhciRevisionOk(0x11UL), "OHCI revision 11h");
    CHECK(!RdcuEhciOhciRevisionOk(0x210UL), "OHCI reserved bit 9");
    CHECK(!RdcuEhciOhciRevisionOk(0x80000010UL), "OHCI reserved bit 31");
    CHECK(!RdcuEhciOhciRevisionOk(0xC0010010UL), "OHCI RAM-like header");
    CHECK(!RdcuEhciOhciRevisionOk(0xFFFFFFFFUL), "OHCI all-ones header");
    CHECK(!RdcuEhciOhciRevisionOk(0), "OHCI zero header");
    CHECK(RdcuEhciOhciPortsOk(0x02000101UL), "OHCI one port with other fields set");
    CHECK(RdcuEhciOhciPortsOk(15UL), "OHCI 15 ports");
    CHECK(!RdcuEhciOhciPortsOk(0x02000100UL), "OHCI no ports");
    CHECK(!RdcuEhciOhciPortsOk(16UL), "OHCI 16 ports");
    CHECK(!RdcuEhciOhciPortsOk(0xFFFFFFFFUL), "OHCI all-ones descriptor");

    CHECK(RdcuEhciCapsOk(0x0100000CUL), "EHCI 0100h, minimum CAPLENGTH");
    CHECK(RdcuEhciCapsOk(0x00950020UL), "EHCI 0095h");
    CHECK(!RdcuEhciCapsOk(0x01000004UL), "EHCI CAPLENGTH 4");
    CHECK(!RdcuEhciCapsOk(0x0001BA0CUL), "EHCI reserved byte");
    CHECK(!RdcuEhciCapsOk(0x02000020UL), "EHCI major version 2");
    CHECK(!RdcuEhciCapsOk(0x00000020UL), "EHCI version 0000h");
    CHECK(!RdcuEhciCapsOk(0xC0010020UL), "EHCI RAM-like header");
    CHECK(!RdcuEhciCapsOk(0xFFFFFFFFUL), "EHCI all-ones header");
}

static void test_take_over_wait(void)
{
    static const struct {
        RDCU_EHCI_U32 State;
        int Wait;
    } cases[] = {
        { 0, 1 }, { 0x10000000UL, 1 }, { 0x20000000UL, 1 },
        { 0x3FFFFFFFUL, 1 }, { 0x40000000UL, 1 }, { 0x4FFFFFFFUL, 1 },
        { 0x50000000UL, 0 }, { 0x50000001UL, 0 }, { 0xE0000000UL, 0 },
        { 0xE4000000UL, 0 }, { 0xF0000000UL, 0 }, { 0xF4000000UL, 0 },
        { 0xFFF00000UL, 0 }, { 0xFFFF0000UL, 0 }, { 0xFFFFF000UL, 0 },
        { 0xFFFFFF00UL, 0 }, { 0xFFFFFFFFUL, 0 }
    };
    unsigned int i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        CHECK_EQ(RdcuEhciTakeOverWait(0, cases[i].State, 0), 0, "NT does not wait");
        CHECK_EQ(RdcuEhciTakeOverWait(1, cases[i].State, 0), cases[i].Wait,
                 "VMM lifecycle boundary, including unsigned exit states");
        CHECK_EQ(RdcuEhciTakeOverWait(1, cases[i].State, 1), 1, "held VMM never proceeds");
        CHECK_EQ(RdcuEhciTakeOverWait(1, cases[i].State, 0xFFFFFFFFUL), 1, "any nonzero hold");
        CHECK_EQ(RdcuEhciTakeOverWait(0, cases[i].State, 1), 0, "NT ignores hold");
        CHECK_EQ(RdcuEhciTakeOverWait(0, cases[i].State, 0xFFFFFFFFUL), 0, "NT ignores any hold");
    }
    CHECK_EQ(RdcuEhciTakeOverWait(2, 0, 0), 1, "any nonzero VMM answer");
    CHECK_EQ(RdcuEhciQuietPace(1, 10), 1000, "bootstrap pacing is one second");
    CHECK_EQ(RdcuEhciQuietPace(0, 17), 17, "ordinary pacing uses the caller's period");
}

static void test_owned(void)
{
    RDCU_EHCI_U32 owned[4];

    owned[0] = 0;
    owned[1] = 0xFEBF1000UL;
    owned[2] = 0;
    owned[3] = 0xFEBF2000UL;
    /* the dword at 08h: class 0C, subclass 03, interface 20, revision 10 */
    CHECK_EQ(RdcuEhciIsOwned(0x0C032010UL, 0xFEBF1000UL, owned, 4), 1, "a started EHCI controller");
    CHECK_EQ(RdcuEhciIsOwned(0x0C032010UL, 0xFEBF2000UL, owned, 4), 1, "the other started one");
    CHECK_EQ(RdcuEhciIsOwned(0x0C032010UL, 0xFEBF1008UL, owned, 4), 1, "prefetchable bit in the BAR's low nibble");
    CHECK_EQ(RdcuEhciIsOwned(0x0C032010UL, 0xFEBF3000UL, owned, 4), 0, "an EHCI controller not started");
    CHECK_EQ(RdcuEhciIsOwned(0x0C030010UL, 0xFEBF1000UL, owned, 4), 0, "a UHCI companion at the same address");
    CHECK_EQ(RdcuEhciIsOwned(0x0C031010UL, 0xFEBF1000UL, owned, 4), 0, "an OHCI companion");
    CHECK_EQ(RdcuEhciIsOwned(0x0C033010UL, 0xFEBF1000UL, owned, 4), 0, "an xHCI controller");
    CHECK_EQ(RdcuEhciIsOwned(0x0C032010UL, 0x0000E001UL, owned, 4), 0, "an I/O BAR is never an EHCI register window");
    CHECK_EQ(RdcuEhciIsOwned(0x0C032010UL, 0x00000000UL, owned, 4), 0, "an unassigned BAR matches the free rows");
    CHECK_EQ(RdcuEhciIsOwned(0x0C032010UL, 0xFEBF1000UL, owned, 0), 0, "nothing started");
    CHECK_EQ(RdcuEhciIsOwned(0xFFFFFFFFUL, 0xFFFFFFFFUL, owned, 4), 0, "a function not there");
}

static void test_hidden(void)
{
    /* identity, the dword at 0, as usbos.h gives it */
    CHECK_EQ(RdcuEhciHiddenRead(0, 4, 1, 0x80), 0x0001FFFFUL, "the identity");
    CHECK_EQ(RdcuEhciHiddenRead(0, 2, 1, 0x80), 0xFFFFUL, "vendor FFFFh");
    CHECK_EQ(RdcuEhciHiddenRead(2, 2, 1, 0x80), 0x0001UL, "device 0001h");
    CHECK_EQ(RdcuEhciHiddenRead(1, 1, 1, 0x80), 0xFFUL, "a byte of the vendor");
    CHECK_EQ(RdcuEhciHiddenRead(2, 1, 1, 0x80), 0x01UL, "the device's low byte");
    /* the header type as the function has it, so that discovery visits the
       device's other functions (usbos.h) */
    CHECK_EQ(RdcuEhciHiddenRead(0x0E, 1, 1, 0x80), 0x80UL, "multi-function header type");
    CHECK_EQ(RdcuEhciHiddenRead(0x0E, 1, 1, 0x00), 0x00UL, "single-function header type");
    CHECK_EQ(RdcuEhciHiddenRead(0x0C, 4, 1, 0x80), 0xFF80FFFFUL, "the dword holding the header type");
    /* everything else all ones */
    CHECK_EQ(RdcuEhciHiddenRead(0x08, 4, 1, 0x80), 0xFFFFFFFFUL, "the class code");
    CHECK_EQ(RdcuEhciHiddenRead(0x10, 4, 1, 0x80), 0xFFFFFFFFUL, "a BAR");
    CHECK_EQ(RdcuEhciHiddenRead(0x04, 2, 1, 0x80), 0xFFFFUL, "the command register");
    /* a function not there: all ones, as the bus answers */
    CHECK_EQ(RdcuEhciHiddenRead(0, 4, 0, 0x80), 0xFFFFFFFFUL, "absent identity");
    CHECK_EQ(RdcuEhciHiddenRead(0x0E, 1, 0, 0x80), 0xFFUL, "absent header type");
    CHECK_EQ(RdcuEhciHiddenRead(0, 3, 1, 0x80), 0x0001FFFFUL, "a size not 1, 2 or 4 read as 4");
}

static void test_clock(void)
{
    RDCU_CLOCK c;
    RDCU_EHCI_U32 i;
    RDCU_EHCI_U32 ms;

    /* NT's usual tick, 10.0144 ms (100144 units of 100 ns) */
    RdcuClockInit(&c, 5000, 100144UL);
    CHECK_EQ(RdcuClockAt(&c, 5000), 0, "no tick, no time");
    CHECK_EQ(RdcuClockAt(&c, 5001), 10, "one tick, 10 ms");
    CHECK_EQ(RdcuClockAt(&c, 5100), 1001, "100 ticks in all, 1001.44 ms, the fractions carried");
    /* 100,000 ticks in one sample: 1,001,440 ms, in steps that fit 32 bits */
    RdcuClockInit(&c, 0, 100144UL);
    CHECK_EQ(RdcuClockAt(&c, 100000UL), 1001440UL, "a long gap, no overflow");
    /* the same time by one tick at a time: no drift */
    RdcuClockInit(&c, 0, 100144UL);
    ms = 0;
    for (i = 1; i <= 100000UL; i++) {
        ms = RdcuClockAt(&c, i);
    }
    CHECK_EQ(ms, 1001440UL, "tick by tick, the same");
    /* the tick count wraps: still a forward step */
    RdcuClockInit(&c, 0xFFFFFFFEUL, 156250UL);
    CHECK_EQ(RdcuClockAt(&c, 0x00000002UL), 62, "four ticks of 15.625 ms over the wrap");
    /* Windows 98's tick, if it reports 1 ms */
    RdcuClockInit(&c, 7, 10000UL);
    CHECK_EQ(RdcuClockAt(&c, 1007), 1000, "1 ms ticks");
    /* an increment of 0 is taken as 10 ms */
    RdcuClockInit(&c, 0, 0);
    CHECK_EQ(RdcuClockAt(&c, 3), 30, "no increment given");
    /* the clock is monotonic for a non-decreasing tick count */
    RdcuClockInit(&c, 0, 100144UL);
    ms = 0;
    for (i = 0; i < 2000; i += 7) {
        RDCU_EHCI_U32 now = RdcuClockAt(&c, i);
        CHECK(now >= ms, "never backwards");
        ms = now;
    }
}

/* The table of reachable controllers: a stopping controller stays
   reachable until the sweep. */
static void test_table(void)
{
    RDCU_EHCI_OWNED t;
    RDCU_EHCI_U32 r[RDCU_EHCI_OWNED_MAX];
    RDCU_EHCI_U32 a, b, i;

    for (i = 0; i < RDCU_EHCI_OWNED_MAX; i++) {
        t.Raw[i] = 0;
        t.State[i] = RDCU_EHCI_ROW_FREE;
    }
    CHECK_EQ(RdcuEhciOwnedAdd(&t, 0), 0, "a raw address of 0 is refused");
    a = RdcuEhciOwnedAdd(&t, 0xFEBF1000UL);
    b = RdcuEhciOwnedAdd(&t, 0xFEBF2000UL);
    CHECK_EQ(a, 1, "the first row");
    CHECK_EQ(b, 2, "the second row");
    CHECK_EQ(RdcuEhciOwnedCount(&t), 2, "two started");
    RdcuEhciOwnedLeave(&t, a);
    CHECK_EQ(RdcuEhciOwnedCount(&t), 1, "a leaving row is not discovered again");
    RdcuEhciOwnedReachable(&t, r);
    CHECK_EQ(RdcuEhciIsOwned(0x0C032010UL, 0xFEBF1000UL, r, RDCU_EHCI_OWNED_MAX), 1, "a leaving controller stays reachable");
    CHECK_EQ(RdcuEhciOwnedAdd(&t, 0xFEBF3000UL), 3, "a leaving row is not reused before the sweep");
    RdcuEhciOwnedSweep(&t);
    RdcuEhciOwnedReachable(&t, r);
    CHECK_EQ(RdcuEhciIsOwned(0x0C032010UL, 0xFEBF1000UL, r, RDCU_EHCI_OWNED_MAX), 0, "hidden after the sweep");
    CHECK_EQ(RdcuEhciIsOwned(0x0C032010UL, 0xFEBF2000UL, r, RDCU_EHCI_OWNED_MAX), 1, "the other untouched");
    CHECK_EQ(RdcuEhciOwnedCount(&t), 2, "two started after the sweep");
    CHECK_EQ(RdcuEhciOwnedAdd(&t, 0xFEBF4000UL), 1, "the swept row reused");
    RdcuEhciOwnedLeave(&t, 0);
    RdcuEhciOwnedLeave(&t, RDCU_EHCI_OWNED_MAX + 1);
    CHECK_EQ(RdcuEhciOwnedCount(&t), 3, "a slot out of range changes nothing");
}

/* A machine for the search of an FDO's own function (RdcuEhciFindController;
   rdc-usb-core record 0041, section 8; roadmap question 411): each function
   its identity, class register (offset 08h), header type and first base
   address register; a bus not listed reads 0 bytes, an empty slot 2 bytes
   of FFh. */
typedef struct _FD_FN {
    RDCU_EHCI_U32 Bus, Dev, Fn;
    RDCU_EHCI_U32 Id;
    RDCU_EHCI_U32 Class;
    RDCU_EHCI_U8  HdrType;
    RDCU_EHCI_U32 Bar0;
    RDCU_EHCI_U32 Len;          /* bytes it answers; 0 the whole read */
} FD_FN;

typedef struct _FD_MACHINE {
    const FD_FN   *Fns;
    int            Count;
    RDCU_EHCI_U32  Buses;       /* bit n: bus n is there */
    RDCU_EHCI_U32  Reads;
} FD_MACHINE;

static void FdPut32(RDCU_EHCI_U8 *B, RDCU_EHCI_U32 V)
{
    B[0] = (RDCU_EHCI_U8)(V & 0xFF);
    B[1] = (RDCU_EHCI_U8)((V >> 8) & 0xFF);
    B[2] = (RDCU_EHCI_U8)((V >> 16) & 0xFF);
    B[3] = (RDCU_EHCI_U8)((V >> 24) & 0xFF);
}

static RDCU_EHCI_U32 FdRead(void *Ctx, RDCU_EHCI_U32 Bus, RDCU_EHCI_U32 Dev,
                            RDCU_EHCI_U32 Fn, RDCU_EHCI_U8 *Buf, RDCU_EHCI_U32 Len)
{
    FD_MACHINE *m = (FD_MACHINE *)Ctx;
    RDCU_EHCI_U32 i;
    int k;

    m->Reads++;
    if (Bus >= 32 || (m->Buses & (1UL << Bus)) == 0) {
        return 0;
    }
    for (i = 0; i < Len; i++) {
        Buf[i] = 0xFF;
    }
    for (k = 0; k < m->Count; k++) {
        const FD_FN *f = &m->Fns[k];

        if (f->Bus == Bus && f->Dev == Dev && f->Fn == Fn) {
            for (i = 0; i < Len; i++) {
                Buf[i] = 0;
            }
            FdPut32(Buf, f->Id);
            FdPut32(Buf + 8, f->Class);
            Buf[0x0E] = f->HdrType;
            if (Len >= 0x14) {
                FdPut32(Buf + 0x10, f->Bar0);
            }
            return (f->Len != 0 && f->Len < Len) ? f->Len : Len;
        }
    }
    return 2;
}

static int FdRun(FD_MACHINE *M, const FD_FN *Fns, int Count, RDCU_EHCI_U32 Buses, RDCU_EHCI_U32 Raw,
                 RDCU_EHCI_U32 *Bus, RDCU_EHCI_U32 *Dev, RDCU_EHCI_U32 *Fn)
{
    M->Fns = Fns;
    M->Count = Count;
    M->Buses = Buses;
    M->Reads = 0;
    *Bus = *Dev = *Fn = 0xEE;
    return RdcuEhciFindController(FdRead, M, 255, Raw, Bus, Dev, Fn);
}

/* The FDO's own function for UsbAddController: the ICH9 set's EHCI at
   00:1d.7 behind its UHCI companions at functions 0 to 2, a second EHCI
   on bus 2, a UHCI whose I/O window has the same low bits, a memory window
   of the same base on another class. */
static void test_find(void)
{
    static const FD_FN ich9[] = {
        { 0, 0x00, 0, 0x29C08086UL, 0x06000000UL, 0x00, 0x00000000UL, 0 },
        { 0, 0x1D, 0, 0x29348086UL, 0x0C030000UL, 0x80, 0x0000C001UL, 0 },
        { 0, 0x1D, 1, 0x29358086UL, 0x0C030000UL, 0x00, 0x0000C021UL, 0 },
        { 0, 0x1D, 2, 0x29368086UL, 0x0C030000UL, 0x00, 0x0000C041UL, 0 },
        { 0, 0x1D, 7, 0x293A8086UL, 0x0C032000UL, 0x00, 0xFEBF1000UL, 0 },
        { 0, 0x05, 0, 0x10008086UL, 0x02000000UL, 0x00, 0xFEBF2000UL, 0 },
        { 2, 0x00, 0, 0x00E01033UL, 0x0C032001UL, 0x00, 0xF0001000UL, 0 },
        { 0, 0x06, 0, 0x71128086UL, 0x0C030000UL, 0x00, 0xF0002001UL, 0 }
    };
    static const FD_FN gaps[] = {
        /* function 0 single-function: its function 7 is not looked at */
        { 0, 0x1D, 0, 0x29348086UL, 0x0C030000UL, 0x00, 0x0000C001UL, 0 },
        { 0, 0x1D, 7, 0x293A8086UL, 0x0C032000UL, 0x00, 0xFEBF1000UL, 0 },
        /* a header read short of BAR0 does not match */
        { 0, 0x07, 0, 0x24CD8086UL, 0x0C032000UL, 0x00, 0xFEBF3000UL, 0x10 }
    };
    FD_MACHINE m;
    RDCU_EHCI_U32 bus, dev, fn;

    CHECK_EQ(FdRun(&m, ich9, 8, 0x5UL, 0xFEBF1000UL, &bus, &dev, &fn), 1, "the ICH9 EHCI found by its window");
    CHECK(bus == 0 && dev == 0x1D && fn == 7, "at 00:1d.7, behind its companions");
    CHECK_EQ(FdRun(&m, ich9, 8, 0x5UL, 0xF0001000UL, &bus, &dev, &fn), 1, "an EHCI on bus 2 found");
    CHECK(bus == 2 && dev == 0 && fn == 0, "at 02:00.0, its prefetch bit masked off");
    CHECK_EQ(FdRun(&m, ich9, 8, 0x5UL, 0xFEBF2000UL, &bus, &dev, &fn), 0, "a window of another class is not an EHCI");
    CHECK_EQ(FdRun(&m, ich9, 8, 0x5UL, 0xF0002000UL, &bus, &dev, &fn), 0, "an I/O window never matches");
    CHECK_EQ(FdRun(&m, ich9, 8, 0x5UL, 0xFEBF4000UL, &bus, &dev, &fn), 0, "no function at that window");
    CHECK(bus == 0xEE && dev == 0xEE && fn == 0xEE, "nothing written when none matches");
    CHECK_EQ(FdRun(&m, ich9, 8, 0x5UL, 0, &bus, &dev, &fn), 0, "a raw address of 0 matches nothing");
    CHECK_EQ(m.Reads, 0, "and reads nothing");
    CHECK_EQ(FdRun(&m, ich9, 8, 0x4UL, 0xFEBF1000UL, &bus, &dev, &fn), 0, "bus 0 not readable: none");
    CHECK_EQ(m.Reads, 1, "one read of bus 0 and no further");
    CHECK_EQ(FdRun(&m, gaps, 3, 0x1UL, 0xFEBF1000UL, &bus, &dev, &fn), 0, "a single-function device's function 7 is not visited");
    CHECK_EQ(FdRun(&m, gaps, 3, 0x1UL, 0xFEBF3000UL, &bus, &dev, &fn), 0, "a header read short of BAR0 does not match");
}

/* A machine's configuration space as HalGetBusData reads it, for the
   SMBus answer: a bus not listed reads 0 bytes, an empty slot 2 bytes of
   FFh, a function its header (Short: only its first 4 bytes). */
typedef struct _SM_FN {
    RDCU_EHCI_U32 Bus, Dev, Fn;
    RDCU_EHCI_U32 Id;
    RDCU_EHCI_U8  Rev;
    RDCU_EHCI_U8  HdrType;
    int           Short;
} SM_FN;

typedef struct _SM_MACHINE {
    const SM_FN   *Fns;
    int            Count;
    RDCU_EHCI_U32  Buses;       /* bit n: bus n is there (buses 0 to 31) */
    RDCU_EHCI_U32  Reads;
    RDCU_EHCI_U32  ReadsOnBus[32];
} SM_MACHINE;

static RDCU_EHCI_U32 SmRead(void *Ctx, RDCU_EHCI_U32 Bus, RDCU_EHCI_U32 Dev,
                            RDCU_EHCI_U32 Fn, RDCU_EHCI_U8 *Buf, RDCU_EHCI_U32 Len)
{
    SM_MACHINE *m = (SM_MACHINE *)Ctx;
    RDCU_EHCI_U32 i;
    int k;

    m->Reads++;
    if (Bus < 32) {
        m->ReadsOnBus[Bus]++;
    }
    if (Bus >= 32 || (m->Buses & (1UL << Bus)) == 0) {
        return 0;
    }
    for (i = 0; i < Len; i++) {
        Buf[i] = 0xFF;
    }
    for (k = 0; k < m->Count; k++) {
        const SM_FN *f = &m->Fns[k];

        if (f->Bus == Bus && f->Dev == Dev && f->Fn == Fn) {
            for (i = 0; i < Len; i++) {
                Buf[i] = (RDCU_EHCI_U8)(0x40 + i);
            }
            Buf[0] = (RDCU_EHCI_U8)(f->Id & 0xFF);
            Buf[1] = (RDCU_EHCI_U8)((f->Id >> 8) & 0xFF);
            Buf[2] = (RDCU_EHCI_U8)((f->Id >> 16) & 0xFF);
            Buf[3] = (RDCU_EHCI_U8)((f->Id >> 24) & 0xFF);
            Buf[8] = f->Rev;
            Buf[0x0E] = f->HdrType;
            return f->Short ? 4 : Len;
        }
    }
    return 2;
}

static RDCU_EHCI_U32 SmRun(SM_MACHINE *M, const SM_FN *Fns, int Count, RDCU_EHCI_U32 Buses,
                           RDCU_EHCI_U32 MaxBus)
{
    int i;

    M->Fns = Fns;
    M->Count = Count;
    M->Buses = Buses;
    M->Reads = 0;
    for (i = 0; i < 32; i++) {
        M->ReadsOnBus[i] = 0;
    }
    return RdcuEhciSmbusRev(SmRead, M, MaxBus);
}

/* The answer to the EHCI core's RdcUsbAmdSmbusRev (rdc-usb-core record
   0040, section 3; record 0015, section 3.5): present, absent, unknown. */
static void test_smbus(void)
{
    /* an SB700 board: host bridge, the SB700's EHCI 1002:4396 at 00:12.2
       (multi-function), its SMBus 1002:4385 at 00:14.0, a card on bus 1 */
    static const SM_FN sb700[] = {
        { 0, 0x00, 0, 0x59561002UL, 0x00, 0x00, 0 },
        { 0, 0x12, 0, 0x43971002UL, 0x00, 0x80, 0 },
        { 0, 0x12, 2, 0x43961002UL, 0x00, 0x00, 0 },
        { 0, 0x14, 0, 0x43851002UL, 0x3B, 0x80, 0 },
        { 1, 0x05, 0, 0x10EC8139UL, 0x10, 0x00, 0 },
    };
    static const SM_FN sb700rev40[] = {
        { 0, 0x14, 0, 0x43851002UL, 0x40, 0x80, 0 },
    };
    static const SM_FN rev0[] = {
        { 0, 0x14, 0, 0x43851002UL, 0x00, 0x00, 0 },
    };
    /* function 3 of a multi-function device, and the same behind a
       function 0 that says it is a single function */
    static const SM_FN multi[] = {
        { 0, 0x14, 0, 0x43831002UL, 0x00, 0x80, 0 },
        { 0, 0x14, 3, 0x43851002UL, 0x14, 0x00, 0 },
    };
    static const SM_FN single[] = {
        { 0, 0x14, 0, 0x43831002UL, 0x00, 0x00, 0 },
        { 0, 0x14, 3, 0x43851002UL, 0x14, 0x00, 0 },
    };
    /* function 0 absent: its device's other functions are not read */
    static const SM_FN nofn0[] = {
        { 0, 0x14, 3, 0x43851002UL, 0x14, 0x00, 0 },
    };
    /* function 0 reading identity 0 */
    static const SM_FN zero[] = {
        { 0, 0x14, 0, 0x00000000UL, 0x00, 0x80, 0 },
        { 0, 0x14, 1, 0x43851002UL, 0x14, 0x00, 0 },
    };
    /* two such functions: the first in the scan's order answers */
    static const SM_FN two[] = {
        { 3, 0x01, 0, 0x43851002UL, 0x3A, 0x00, 0 },
        { 0, 0x1F, 0, 0x43851002UL, 0x12, 0x00, 0 },
    };
    static const SM_FN farbus[] = {
        { 0, 0x00, 0, 0x80861237UL, 0x00, 0x00, 0 },
        { 5, 0x00, 0, 0x43851002UL, 0x3B, 0x00, 0 },
    };
    /* no SMBus function: an ICH9 board's host bridge, UHCI and EHCI */
    static const SM_FN ich9[] = {
        { 0, 0x00, 0, 0x29C08086UL, 0x00, 0x00, 0 },
        { 0, 0x1D, 0, 0x29348086UL, 0x02, 0x80, 0 },
        { 0, 0x1D, 7, 0x293A8086UL, 0x02, 0x00, 0 },
    };
    static const SM_FN shortrd[] = {
        { 0, 0x14, 0, 0x43851002UL, 0x3B, 0x80, 1 },
    };
    SM_MACHINE m;

    /* present */
    CHECK_EQ(SmRun(&m, sb700, 5, 0x3UL, 255), 0x3BUL, "the SB700's SMBus revision 3Bh");
    CHECK_EQ(SmRun(&m, sb700rev40, 1, 0x1UL, 255), 0x40UL, "revision 40h, as read");
    CHECK_EQ(SmRun(&m, rev0, 1, 0x1UL, 255), 0x00UL, "revision 0 read as 0");
    CHECK_EQ(SmRun(&m, multi, 2, 0x1UL, 255), 0x14UL, "function 3 behind a multi-function function 0");
    CHECK_EQ(SmRun(&m, two, 2, 0x9UL, 255), 0x12UL, "the first in the core's order: bus 0 before bus 3");
    CHECK_EQ(SmRun(&m, farbus, 2, 0x21UL, 255), 0x3BUL, "on bus 5, buses 1 to 4 not there");
    CHECK_EQ(m.ReadsOnBus[2], 1UL, "a bus not there costs one read");
    /* absent */
    CHECK_EQ(SmRun(&m, ich9, 3, 0x1UL, 255), 0UL, "none on an ICH9 board: 0");
    CHECK_EQ(m.ReadsOnBus[0], 32UL + 7UL, "bus 0: every device, the other functions of the multi-function one alone");
    CHECK_EQ(m.Reads, 32UL + 7UL + 255UL, "every other bus one read");
    CHECK_EQ(SmRun(&m, single, 2, 0x1UL, 255), 0UL, "function 3 behind a single-function function 0 is not read, as the core's scan");
    CHECK_EQ(SmRun(&m, nofn0, 1, 0x1UL, 255), 0UL, "no function 0: the device's other functions not read");
    CHECK_EQ(SmRun(&m, zero, 2, 0x1UL, 255), 0UL, "function 0 reading identity 0: the device passed over");
    CHECK_EQ(SmRun(&m, farbus, 2, 0x21UL, 4), 0UL, "beyond the bus asked for: 0");
    CHECK_EQ(SmRun(&m, sb700, 0, 0x1UL, 255), 0UL, "bus 0 with nothing on it: 0");
    /* unknown */
    CHECK_EQ(SmRun(&m, sb700, 5, 0x0UL, 255), RDCU_EHCI_SMBUS_UNKNOWN, "bus 0 not readable: the system cannot tell");
    CHECK_EQ(m.Reads, 1UL, "and nothing more read");
    CHECK_EQ(SmRun(&m, sb700, 5, 0x2UL, 255), RDCU_EHCI_SMBUS_UNKNOWN, "bus 0 not readable, bus 1 there: still unknown");
    CHECK_EQ(SmRun(&m, shortrd, 1, 0x1UL, 255), RDCU_EHCI_SMBUS_UNKNOWN, "found, its revision not read: unknown");
    CHECK(RDCU_EHCI_SMBUS_UNKNOWN > 0xFFUL, "unknown is not an answer to the core (any value above FFh)");
}


/* An 18-byte device descriptor: class, subclass, protocol, VID 0409, PID
   55AA, bcdDevice 0100. */
static void device_desc(UCHAR *d, UCHAR cls, UCHAR sub, UCHAR prot)
{
    memset(d, 0, 18);
    d[0] = 18; d[1] = 1; d[2] = 0x00; d[3] = 0x02;
    d[4] = cls; d[5] = sub; d[6] = prot; d[7] = 64;
    d[8] = 0x09; d[9] = 0x04; d[10] = 0xAA; d[11] = 0x55;
    d[12] = 0x00; d[13] = 0x01; d[17] = 1;
}

static void test_node_ids(void)
{
    UCHAR d[18];
    char out[160];
    RDCU_EHCI_U32 used = 0;
    static const char hubdev[] = "USB\\RDCUEHCI_HUB&VID_0409&PID_55AA";
    static const char comphw[] = "USB\\RDCUEHCI_COMPOSITE&VID_0409&PID_55AA&REV_0100\0"
                                 "USB\\RDCUEHCI_COMPOSITE&VID_0409&PID_55AA\0"
                                 "USB\\RDCUEHCI_COMPOSITE\0";

    device_desc(d, 9, 0, 2);
    CHECK_EQ(RdcuEhciNodeId(RDCU_EHCI_NODE_HUB, RDCU_EHCI_ID_DEVICE, d, out, sizeof(out), &used),
             RDCU_EHCI_ID_OK, "a hub's device id");
    CHECK_EQ(used, sizeof(hubdev), "its length, the NUL counted");
    CHECK_EQ(memcmp(out, hubdev, sizeof(hubdev)), 0, "USB\\RDCUEHCI_HUB&VID_vvvv&PID_pppp");
    device_desc(d, 0, 0, 0);
    CHECK_EQ(RdcuEhciNodeId(RDCU_EHCI_NODE_COMPOSITE, RDCU_EHCI_ID_HARDWARE, d, out, sizeof(out), &used),
             RDCU_EHCI_ID_OK, "a composite's hardware ids");
    CHECK_EQ(used, sizeof(comphw), "three ids and the closing NUL");
    CHECK_EQ(memcmp(out, comphw, sizeof(comphw)), 0, "with REV, without, then the bare id the INF names");
    CHECK_EQ(RdcuEhciNodeId(RDCU_EHCI_NODE_COMPOSITE, RDCU_EHCI_ID_HARDWARE, d, out, 10, &used),
             RDCU_EHCI_ID_TOO_SMALL, "too small a buffer");
    CHECK_EQ(used, sizeof(comphw), "the length needed even so");
    CHECK_EQ(RdcuEhciNodeId(RDCU_EHCI_NODE_COMPOSITE, 2, d, out, sizeof(out), &used),
             RDCU_EHCI_ID_BAD_PARAM, "no compatible id");
    CHECK_EQ(RdcuEhciNodeId(7, RDCU_EHCI_ID_DEVICE, d, out, sizeof(out), &used),
             RDCU_EHCI_ID_BAD_PARAM, "an unknown node");
    CHECK_EQ(RdcuEhciNodeId(RDCU_EHCI_NODE_HUB, RDCU_EHCI_ID_DEVICE, d, 0, 0, &used),
             RDCU_EHCI_ID_TOO_SMALL, "a length query");
    CHECK_EQ(used, sizeof(hubdev), "answers the length");
}

static void test_parent_kind(void)
{
    CHECK_EQ(RdcuEhciParentKind(0, 0), RDCU_EHCI_PARENT_ROOT, "a device on a root port: the root hub's");
    CHECK_EQ(RdcuEhciParentKind(0, 1), RDCU_EHCI_PARENT_HUB, "a device behind a hub: the hub's");
    CHECK_EQ(RdcuEhciParentKind(1, 0), RDCU_EHCI_PARENT_COMPOSITE, "a function: its composite's");
    CHECK_EQ(RdcuEhciParentKind(1, 1), RDCU_EHCI_PARENT_COMPOSITE, "a function behind a hub: its composite's");
}

/* The root hub's PDO at its controller's removal (rdcu_ehci_pnp.c,
   RootHubDrop; issue 0029; design record 0015, section 5.3.2): deleted when
   PnP removed it or never learned of it; on 2000 and XP also when it never
   started and was not surprise-removed, the devnode Windows 2000 sent no
   remove; one that started, or was surprise-removed, awaiting its remove
   kept for it. Arguments: reported, removed, started, surprise, NT. */
static void test_root_hub_drop(void)
{
    int nt;
    int surprise;

    for (nt = 0; nt <= 1; nt++) {
        for (surprise = 0; surprise <= 1; surprise++) {
            CHECK_EQ(RdcuEhciRootHubDropDeletes(0, 0, 0, surprise, nt), 1, "never reported: deleted");
            CHECK_EQ(RdcuEhciRootHubDropDeletes(0, 0, 1, surprise, nt), 1, "never reported, started: deleted");
            CHECK_EQ(RdcuEhciRootHubDropDeletes(1, 1, 0, surprise, nt), 1, "removed by PnP: deleted");
            CHECK_EQ(RdcuEhciRootHubDropDeletes(1, 1, 1, surprise, nt), 1, "started and removed by PnP: deleted");
            CHECK_EQ(RdcuEhciRootHubDropDeletes(1, 0, 1, surprise, nt), 0, "started, its remove still to come: kept for it");
        }
    }
    CHECK_EQ(RdcuEhciRootHubDropDeletes(1, 0, 0, 0, 1), 1, "2000 and XP, reported, never started, no remove: deleted");
    CHECK_EQ(RdcuEhciRootHubDropDeletes(1, 0, 0, 1, 1), 0, "2000 and XP, never started but surprise-removed, its remove still to come: kept for it");
    CHECK_EQ(RdcuEhciRootHubDropDeletes(1, 0, 0, 0, 0), 0, "98 SE and ME, reported, never started, no remove: kept as before");
    CHECK_EQ(RdcuEhciRootHubDropDeletes(1, 0, 0, 1, 0), 0, "98 SE and ME, surprise-removed, no remove: kept as before");
}

/* The callers share this removal decision. */
static void test_node_deletable(void)
{
    enum { PASS = RDCU_EHCI_DELETE_PASS, REMOVE = RDCU_EHCI_DELETE_REMOVE,
           PARENT = RDCU_EHCI_DELETE_PARENT };
    static const struct {
        int present, reported, missing, removed, busy, finalRemove, caller, deletes;
        const char *label;
    } cases[] = {
        {1, 1, 0, 1, 0, 1, REMOVE, 0, "present on REMOVE"},
        {0, 1, 0, 1, 0, 1, REMOVE, 0, "gone before omission on REMOVE"},
        {0, 1, 1, 1, 0, 1, REMOVE, 1, "omitted on NT REMOVE"},
        {0, 1, 1, 1, 0, 0, REMOVE, 0, "omitted on 98/ME REMOVE"},
        {0, 0, 0, 0, 0, 1, PASS, 1, "never reported on worker pass"},
        {0, 1, 0, 1, 0, 0, PASS, 0, "gone before omission on 98/ME pass"},
        {0, 1, 1, 1, 0, 0, PASS, 1, "omitted and removed on 98/ME pass"},
        {0, 1, 1, 1, 0, 1, PASS, 0, "worker does not replace REMOVE on NT"},
        {0, 1, 1, 0, 0, 1, PARENT, 0, "parent keeps reported orphan"},
        {0, 1, 1, 1, 0, 1, PARENT, 1, "parent drops previously removed child"},
        {0, 0, 0, 0, 1, 1, PASS, 0, "busy never reported PDO"},
        {0, 1, 1, 1, 1, 0, PASS, 0, "busy missing PDO on 98/ME pass"},
        {0, 1, 1, 1, 1, 1, REMOVE, 0, "busy missing PDO on NT REMOVE"},
        {0, 1, 1, 1, 1, 1, PARENT, 0, "busy child on parent removal"},
    };
    unsigned int i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        CHECK_EQ(RdcuEhciNodeDeletable(cases[i].present, cases[i].reported, cases[i].missing,
                                      cases[i].removed, cases[i].busy, cases[i].finalRemove, cases[i].caller),
                 cases[i].deletes, cases[i].label);
    }
}

/* The set of changed parents of one pass (rdcu_ehci_tree.c, Dirty): each
   once, and a full set reported, never silently dropped. */
static void test_dirty(void)
{
    void *set[3];
    RDCU_EHCI_U32 n = 0;
    int a, b, c, d;

    CHECK_EQ(RdcuEhciDirtyAdd(set, &n, 3, NULL), 1, "no parent: nothing to add");
    CHECK_EQ(n, 0, "no parent: the set unchanged");
    CHECK_EQ(RdcuEhciDirtyAdd(set, &n, 3, &a), 1, "a first parent added");
    CHECK_EQ(RdcuEhciDirtyAdd(set, &n, 3, &a), 1, "the same parent again: in the set");
    CHECK_EQ(n, 1, "the same parent once");
    CHECK_EQ(RdcuEhciDirtyAdd(set, &n, 3, &b), 1, "a second added");
    CHECK_EQ(RdcuEhciDirtyAdd(set, &n, 3, &c), 1, "a third added, the set full");
    CHECK_EQ(RdcuEhciDirtyAdd(set, &n, 3, &a), 1, "a parent already there, the set full: in the set");
    CHECK_EQ(RdcuEhciDirtyAdd(set, &n, 3, &d), 0, "a fourth, the set full: reported as an overflow");
    CHECK_EQ(n, 3, "the full set unchanged");
    CHECK(set[0] == (void *)&a && set[1] == (void *)&b && set[2] == (void *)&c, "the parents in the order given");
}

/* The end of a pass (rdcu_ehci_tree.c, RdcuEhciTreeService): a composite
   never reported goes with its function, and it is itself in the set of
   changed parents; the deletes free it, so every invalidation must come
   before them. A fake tree records each step and whether the parent it
   touches was alive. */
typedef struct {
    char log[16];
    int n;
    int alive[2];       /* parent 0, the root hub; parent 1, the composite */
    int touched_dead;
} PASS_FAKE;

static void fake_one(void *ctx, void *parent)
{
    PASS_FAKE *f = (PASS_FAKE *)ctx;
    int p = *(int *)parent;

    f->log[f->n++] = (char)('0' + p);
    if (!f->alive[p]) {
        f->touched_dead = 1;
    }
}

static void fake_all(void *ctx)
{
    PASS_FAKE *f = (PASS_FAKE *)ctx;

    f->log[f->n++] = 'A';
    if (!f->alive[0] || !f->alive[1]) {
        f->touched_dead = 1;
    }
}

static void fake_delete(void *ctx)
{
    PASS_FAKE *f = (PASS_FAKE *)ctx;

    f->log[f->n++] = 'D';
    f->alive[1] = 0;    /* the composite, gone and never reported, freed */
}

static void test_pass_end(void)
{
    int root = 0, comp = 1;
    void *set[2];
    PASS_FAKE f;

    set[0] = &root;
    set[1] = &comp;
    memset(&f, 0, sizeof(f));
    f.alive[0] = f.alive[1] = 1;
    RdcuEhciPassEnd(set, 2, 0, fake_all, fake_one, fake_delete, &f);
    CHECK_EQ(strcmp(f.log, "01D"), 0, "each changed parent invalidated, then the deletes");
    CHECK_EQ(f.touched_dead, 0, "no parent invalidated after the deletes freed it");

    memset(&f, 0, sizeof(f));
    f.alive[0] = f.alive[1] = 1;
    RdcuEhciPassEnd(set, 2, 1, fake_all, fake_one, fake_delete, &f);
    CHECK_EQ(strcmp(f.log, "A01D"), 0, "an overflow: every parent, the set, then the deletes");
    CHECK_EQ(f.touched_dead, 0, "an overflow: nothing invalidated after the deletes");

    memset(&f, 0, sizeof(f));
    f.alive[0] = f.alive[1] = 1;
    RdcuEhciPassEnd(set, 0, 0, fake_all, fake_one, fake_delete, &f);
    CHECK_EQ(strcmp(f.log, "D"), 0, "no changed parent: the deletes alone");
}

/* A URB request queued against a cancel (usbdi.c, Queue). */
static void test_queue_cancel(void)
{
    CHECK_EQ(RdcuEhciQueueCancel(0, 0), RDCU_EHCI_QUEUE_KEEP, "not cancelled: stays queued");
    CHECK_EQ(RdcuEhciQueueCancel(1, 1), RDCU_EHCI_QUEUE_UNDO, "cancelled, routine taken back: dequeued and completed here");
    CHECK_EQ(RdcuEhciQueueCancel(1, 0), RDCU_EHCI_QUEUE_LEAVE, "cancelled, routine taken by IoCancelIrp: left queued for it");
}

/* Appends an interface descriptor (alternate 0, one endpoint) and its
   endpoint to c at *n. */
static void iface(UCHAR *c, ULONG *n, UCHAR num, UCHAR cls, UCHAR sub)
{
    UCHAR *p = c + *n;

    p[0] = 9; p[1] = 4; p[2] = num; p[3] = 0; p[4] = 1; p[5] = cls; p[6] = sub; p[7] = 0; p[8] = 0;
    p += 9;
    p[0] = 7; p[1] = 5; p[2] = (UCHAR)(0x81 + num); p[3] = 3; p[4] = 8; p[5] = 0; p[6] = 10;
    *n += 16;
}

/* Closes a configuration descriptor of n bytes and ifs interfaces. */
static void config_close(UCHAR *c, ULONG n, UCHAR ifs)
{
    c[0] = 9; c[1] = 2; c[2] = (UCHAR)n; c[3] = (UCHAR)(n >> 8); c[4] = ifs; c[5] = 1; c[6] = 0; c[7] = 0x80; c[8] = 50;
}

/* A devnode kept across its controller's stop (issue 0018; design record
   0016, section 14). */
static void test_dormant_keep(void)
{
    int r, st, rm;

    CHECK_EQ(RdcuEhciDormantKeep(1, 1, 0), 1, "reported, stopped, not removed: kept dormant");
    CHECK_EQ(RdcuEhciDormantKeep(1, 0, 0), 0, "started (an unplug): goes");
    CHECK_EQ(RdcuEhciDormantKeep(0, 1, 0), 0, "never reported: goes");
    CHECK_EQ(RdcuEhciDormantKeep(1, 1, 1), 0, "removed (the disable of 2000 and XP): goes");
    for (r = 0; r < 2; r++) {
        for (st = 0; st < 2; st++) {
            for (rm = 0; rm < 2; rm++) {
                CHECK_EQ(RdcuEhciDormantKeep(r, st, rm), r && st && !rm, "the keep's table");
            }
        }
    }
}

/* A hub's devnode kept listed, and never again once retired (issue 0018,
   the retired hub). */
static void test_hub_keep(void)
{
    int d, r, rep, st, rm;

    CHECK_EQ(RdcuEhciHubKeep(0, 0, 1, 1, 0), 1, "stopped, reported, not removed: kept");
    CHECK_EQ(RdcuEhciHubKeep(1, 0, 0, 0, 0), 1, "dormant already: kept");
    CHECK_EQ(RdcuEhciHubKeep(0, 1, 1, 1, 0), 0, "retired, though stopped and not removed: not kept again");
    CHECK_EQ(RdcuEhciHubKeep(1, 1, 1, 1, 0), 0, "retired wins over a dormant mark");
    CHECK_EQ(RdcuEhciHubKeep(0, 0, 1, 0, 0), 0, "started (an unplug): goes");
    for (d = 0; d < 2; d++) {
        for (r = 0; r < 2; r++) {
            for (rep = 0; rep < 2; rep++) {
                for (st = 0; st < 2; st++) {
                    for (rm = 0; rm < 2; rm++) {
                        CHECK_EQ(RdcuEhciHubKeep(d, r, rep, st, rm), !r && (d || (rep && st && !rm)),
                                 "the hub keep's table");
                    }
                }
            }
        }
    }
}

static void test_dormant_found(void)
{
    int si, sd, sp, pa;

    CHECK_EQ(RdcuEhciDormantFound(0, 1, 1, RDCU_EHCI_PARENT_OK), RDCU_EHCI_FOUND_NONE,
             "another instance id: nothing");
    CHECK_EQ(RdcuEhciDormantFound(1, 1, 1, RDCU_EHCI_PARENT_OK), RDCU_EHCI_FOUND_REVIVE,
             "same instance, device, place and parent: given back");
    CHECK_EQ(RdcuEhciDormantFound(1, 0, 1, RDCU_EHCI_PARENT_OK), RDCU_EHCI_FOUND_REPLACED,
             "another device: replaced");
    CHECK_EQ(RdcuEhciDormantFound(1, 1, 0, RDCU_EHCI_PARENT_OK), RDCU_EHCI_FOUND_REPLACED,
             "the same device at another place (a serial number moved): replaced");
    CHECK_EQ(RdcuEhciDormantFound(1, 1, 1, RDCU_EHCI_PARENT_OTHER), RDCU_EHCI_FOUND_REPLACED,
             "under another parent devnode: replaced");
    CHECK_EQ(RdcuEhciDormantFound(1, 1, 1, RDCU_EHCI_PARENT_WAIT), RDCU_EHCI_FOUND_WAIT,
             "its parent devnode not given back yet: a later pass");
    CHECK_EQ(RdcuEhciDormantFound(1, 0, 1, RDCU_EHCI_PARENT_WAIT), RDCU_EHCI_FOUND_REPLACED,
             "another device, parent pending: replaced at once");
    for (si = 0; si < 2; si++) {
        for (sd = 0; sd < 2; sd++) {
            for (sp = 0; sp < 2; sp++) {
                for (pa = 0; pa < 3; pa++) {
                    int want = !si ? RDCU_EHCI_FOUND_NONE :
                               (!sd || !sp || pa == RDCU_EHCI_PARENT_OTHER) ? RDCU_EHCI_FOUND_REPLACED :
                               pa == RDCU_EHCI_PARENT_OK ? RDCU_EHCI_FOUND_REVIVE : RDCU_EHCI_FOUND_WAIT;
                    CHECK_EQ(RdcuEhciDormantFound(si, sd, sp, pa), want, "the found table");
                }
            }
        }
    }
}

static void place(RDCU_EHCI_PLACE *P, ULONG Pci, ULONG Ports, const UCHAR *Path)
{
    ULONG i;

    memset(P, 0, sizeof(*P));
    P->Pci = Pci;
    P->Ports = Ports;
    for (i = 0; i < Ports && i < RDCU_EHCI_PATH_MAX; i++) {
        P->Path[i] = Path[i];
    }
}

static void test_same_place(void)
{
    static const UCHAR a[8] = { 1, 3, 2, 4, 1, 1, 1, 2 };
    static const UCHAR b[8] = { 1, 4, 2, 4, 1, 1, 1, 2 };
    RDCU_EHCI_PLACE x, y;
    ULONG i;

    place(&x, 0x00001D07UL, 3, a);
    place(&y, 0x00001D07UL, 3, a);
    CHECK_EQ(RdcuEhciSamePlace(&x, &y), 1, "the same controller and path");
    y.Pci = 0x00000700UL;
    CHECK_EQ(RdcuEhciSamePlace(&x, &y), 0, "another controller's PCI location");
    place(&y, 0x00001D07UL, 3, b);
    CHECK_EQ(RdcuEhciSamePlace(&x, &y), 0, "an intermediate hub's port differs (issue 0018, the review's case)");
    for (i = 0; i < 3; i++) {
        place(&y, 0x00001D07UL, 3, a);
        y.Path[i] ^= 0x08;
        CHECK_EQ(RdcuEhciSamePlace(&x, &y), 0, "each port of the path counts");
    }
    place(&y, 0x00001D07UL, 2, a);
    CHECK_EQ(RdcuEhciSamePlace(&x, &y), 0, "a shorter path: another depth");
    y.Path[2] = a[2];
    CHECK_EQ(RdcuEhciSamePlace(&x, &y), 0, "  even with the same bytes behind it");
    place(&x, 0x00001D07UL, 3, a);
    place(&y, 0x00001D07UL, 3, a);
    y.Path[3] = 9;
    CHECK_EQ(RdcuEhciSamePlace(&x, &y), 1, "bytes past the path are not read");
    place(&x, 0, 0, a);
    place(&y, 0, 0, a);
    CHECK_EQ(RdcuEhciSamePlace(&x, &y), 0, "no place is never the same");
    place(&x, 1, RDCU_EHCI_PATH_MAX, a);
    place(&y, 1, RDCU_EHCI_PATH_MAX, a);
    CHECK_EQ(RdcuEhciSamePlace(&x, &y), 1, "the longest path compared whole");
    y.Path[RDCU_EHCI_PATH_MAX - 1] ^= 1;
    CHECK_EQ(RdcuEhciSamePlace(&x, &y), 0, "  its last port counts");
    {
        struct { RDCU_EHCI_PLACE p; UCHAR pad[8]; } wa, wb;

        memset(&wa, 0, sizeof(wa));
        memset(&wb, 0, sizeof(wb));
        wa.p.Pci = wb.p.Pci = 1;
        wa.p.Ports = wb.p.Ports = RDCU_EHCI_PATH_MAX + 1;
        CHECK_EQ(RdcuEhciSamePlace(&wa.p, &wb.p), 0, "a path past the limit: never the same");
    }
}

static void test_hub_same_instance(void)
{
    CHECK_EQ(RdcuEhciHubSameInstance(1, 1, 1, 0, 0), 1, "the same serial number anywhere: the same id");
    CHECK_EQ(RdcuEhciHubSameInstance(1, 1, 0, 1, 1), 0, "two serial numbers that differ: two ids");
    CHECK_EQ(RdcuEhciHubSameInstance(1, 0, 0, 1, 1), 0, "one with a serial number, one without: two ids");
    CHECK_EQ(RdcuEhciHubSameInstance(0, 1, 0, 1, 1), 0, "  either way round");
    CHECK_EQ(RdcuEhciHubSameInstance(0, 0, 0, 1, 1), 1, "neither, same parent and port: the same id");
    CHECK_EQ(RdcuEhciHubSameInstance(0, 0, 0, 1, 0), 0, "neither, another port: two ids");
    CHECK_EQ(RdcuEhciHubSameInstance(0, 0, 0, 0, 1), 0, "neither, another parent: two ids");
}

/* A configuration of two interfaces, the second with an alternate of two
   endpoints and a class descriptor between them. */
static ULONG cfg_two(UCHAR *c)
{
    static const UCHAR body[] = {
        9, 4, 0, 0, 1, 3, 1, 1, 0,          /* interface 0.0 */
        7, 5, 0x81, 3, 8, 0, 10,            /* its endpoint */
        9, 4, 1, 0, 0, 3, 0, 0, 0,          /* interface 1.0, no endpoint */
        9, 4, 1, 1, 2, 3, 0, 0, 0,          /* interface 1.1 */
        9, 0x21, 0x11, 1, 0, 1, 0x22, 50, 0, /* a class descriptor */
        7, 5, 0x82, 3, 0x40, 0x10, 4,       /* endpoint, high-bandwidth bits */
        7, 5, 0x03, 2, 0, 2, 0              /* a bulk endpoint */
    };
    ULONG n = 9 + sizeof(body);

    memcpy(c + 9, body, sizeof(body));
    config_close(c, n, 2);
    return n;
}

static void test_cfg_walk(void)
{
    UCHAR c[96];
    ULONG n = cfg_two(c);
    ULONG at;

    CHECK_EQ(n, 66, "the test's configuration: 66 bytes");

    CHECK_EQ(RdcuEhciCfgFindIface(c, n, 0, 0), 9, "interface 0.0 right after the header");
    CHECK_EQ(RdcuEhciCfgFindIface(c, n, 1, 0), 25, "interface 1.0");
    at = RdcuEhciCfgFindIface(c, n, 1, 1);
    CHECK_EQ(at, 34, "interface 1.1, an alternate");
    CHECK_EQ(RdcuEhciCfgFindIface(c, n, 1, 2), RDCU_EHCI_CFG_NONE, "an alternate the copy lacks");
    CHECK_EQ(RdcuEhciCfgFindIface(c, n, 2, 0), RDCU_EHCI_CFG_NONE, "an interface the copy lacks");
    CHECK_EQ(RdcuEhciCfgFindIface(c, 42, 1, 1), RDCU_EHCI_CFG_NONE, "a descriptor past the length is not read");
    CHECK_EQ(RdcuEhciCfgFindIface(c, 43, 1, 1), 34, "  one that ends at the length is");
    CHECK_EQ(RdcuEhciCfgFindIface(0, n, 0, 0), RDCU_EHCI_CFG_NONE, "no copy");
    CHECK_EQ(RdcuEhciCfgEndpoint(c, n, 9, 0), 18, "interface 0's endpoint");
    CHECK_EQ(RdcuEhciCfgEndpoint(c, n, 9, 1), RDCU_EHCI_CFG_NONE, "  and no second: the next interface ends it");
    CHECK_EQ(RdcuEhciCfgEndpoint(c, n, 25, 0), RDCU_EHCI_CFG_NONE, "interface 1.0 has none");
    CHECK_EQ(RdcuEhciCfgEndpoint(c, n, at, 0), 52, "1.1's first endpoint, past the class descriptor");
    CHECK_EQ(RdcuEhciCfgEndpoint(c, n, at, 1), 59, "1.1's second endpoint");
    CHECK_EQ(RdcuEhciCfgEndpoint(c, n, at, 2), RDCU_EHCI_CFG_NONE, "1.1 has no third");
    CHECK_EQ(RdcuEhciCfgEndpoint(c, 65, at, 1), RDCU_EHCI_CFG_NONE, "an endpoint past the length is not read");
    c[43] = 0;
    CHECK_EQ(RdcuEhciCfgEndpoint(c, n, at, 0), RDCU_EHCI_CFG_NONE, "a zero length ends the walk");
    c[18] = 0;
    CHECK_EQ(RdcuEhciCfgFindIface(c, n, 1, 0), RDCU_EHCI_CFG_NONE, "  for the interface search too");
}

/* The kit's USBD_INTERFACE_INFORMATION and USBD_PIPE_INFORMATION, mirrored
   so the suite needs no kit header, for RdcuEhciSelectWalk's Fixed and
   PipeBytes (the driver passes the kit's own; rdcu_hcd_cfg.c holds the two
   equal member by member on x86 and amd64). */
typedef struct _SEL_PIPE_INFO {
    unsigned short MaxPacket;
    unsigned char  Addr;
    unsigned char  Interval;
    unsigned long  Type;
    void          *Handle;
    unsigned long  MaxXfer;
    unsigned long  Flags;
} SEL_PIPE_INFO;

typedef struct _SEL_IFACE_INFO {
    unsigned short Length;
    unsigned char  Number;
    unsigned char  Alternate;
    unsigned char  Class;
    unsigned char  SubClass;
    unsigned char  Protocol;
    unsigned char  Reserved;
    void          *Handle;
    unsigned long  Pipes;
    SEL_PIPE_INFO  P[1];
} SEL_IFACE_INFO;

#define SEL_FIXED      ((unsigned long)((char *)&((SEL_IFACE_INFO *)0)->P - (char *)0))
#define SEL_PIPEBYTES  ((unsigned long)sizeof(SEL_PIPE_INFO))

/* A QEMU usb-net ECM configuration (value 2): interface 0 comm with one
   interrupt endpoint, interface 1 data with alternate 0 empty and alternate
   1 with two bulk endpoints. Returns its length. */
static ULONG ecm_cfg(UCHAR *c)
{
    static const UCHAR body[] = {
        9, 4, 0, 0, 1, 2, 2, 1, 0,          /* interface 0.0, comm, one endpoint */
        7, 5, 0x81, 3, 8, 0, 10,            /* its interrupt endpoint */
        9, 4, 1, 0, 0, 10, 0, 0, 0,         /* interface 1.0, data, none */
        9, 4, 1, 1, 2, 10, 0, 0, 0,         /* interface 1.1, two endpoints */
        7, 5, 0x01, 2, 0x40, 0, 0,          /* a bulk endpoint */
        7, 5, 0x02, 2, 0x40, 0, 0           /* another bulk endpoint */
    };
    ULONG n = 9 + sizeof(body);

    memcpy(c + 9, body, sizeof(body));
    c[0] = 9; c[1] = 2; c[2] = (UCHAR)n; c[3] = (UCHAR)(n >> 8);
    c[4] = 2; c[5] = 2; c[6] = 0; c[7] = 0x80; c[8] = 50;
    return n;
}

/* One interface entry appended to list: its Length the fixed part and
   endpoints pipe slots, the rest zero. */
static void sel_append(UCHAR *list, ULONG *n, UCHAR num, UCHAR alt, ULONG endpoints)
{
    ULONG len = SEL_FIXED + endpoints * SEL_PIPEBYTES;

    memset(list + *n, 0, len);
    list[*n] = (UCHAR)len;
    list[*n + 1] = (UCHAR)(len >> 8);
    list[*n + 2] = num;
    list[*n + 3] = alt;
    *n += len;
}

/* A terminator (Length 0) appended, a full entry's bytes. */
static void sel_term(UCHAR *list, ULONG *n)
{
    memset(list + *n, 0, SEL_FIXED);
    *n += SEL_FIXED;
}

/* RdcuEhciSelectWalk on the ECM configuration and its entries: the client's
   configuration accepted with its pairs and value, every refusal, the
   terminator. */
static void test_select_walk(void)
{
    UCHAR cfg[96];
    UCHAR list[8192];
    ULONG cfgLen = ecm_cfg(cfg);
    ULONG ln;
    RDCU_EHCI_SEL s;
    ULONG i;

    CHECK_EQ(cfgLen, 57, "the ECM configuration: 57 bytes");
    CHECK_EQ(SEL_FIXED, 12 + (unsigned long)sizeof(void *) + (sizeof(void *) == 8 ? 4UL : 0UL),
             "the entry's fixed part: 16 on x86, 24 on amd64");
    CHECK_EQ(SEL_PIPEBYTES, 16 + (unsigned long)sizeof(void *), "one pipe: 20 on x86, 24 on amd64");

    /* the client's configuration 2 accepted: pairs (0,0), (1,1), value 2 */
    ln = 0;
    sel_append(list, &ln, 0, 0, 1);
    sel_append(list, &ln, 1, 1, 2);
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_OK,
             "the client's configuration 2 accepted");
    CHECK_EQ(s.Total, cfgLen, "its wTotalLength");
    CHECK_EQ(s.Value, 2, "its bConfigurationValue");
    CHECK_EQ(s.Count, 2, "two pairs");
    CHECK_EQ(s.Pairs[0], 0, "pair 0's interface");
    CHECK_EQ(s.Pairs[1], 0, "pair 0's alternate");
    CHECK_EQ(s.Pairs[2], 1, "pair 1's interface");
    CHECK_EQ(s.Pairs[3], 1, "pair 1's alternate");

    /* a terminator (Length 0) ends the walk */
    ln = 0;
    sel_append(list, &ln, 0, 0, 1);
    sel_term(list, &ln);
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_OK,
             "a terminator ends the walk");
    CHECK_EQ(s.Count, 1, "the entry before it alone");

    /* no entries: the configuration selected with none */
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, 0, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_OK,
             "no entries");
    CHECK_EQ(s.Count, 0, "no pairs");
    CHECK_EQ(s.Value, 2, "the value still the descriptor's");

    /* a NULL descriptor: the unconfigure, nothing judged */
    CHECK_EQ(RdcuEhciSelectWalk(&s, NULL, 0, list, 0, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_OK,
             "a NULL descriptor: the unconfigure");
    CHECK_EQ(s.Count, 0, "no pairs");
    CHECK_EQ(s.Value, 0, "no value");

    /* an interface or alternate the descriptor lacks */
    ln = 0;
    sel_append(list, &ln, 2, 0, 0);
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_REFUSED,
             "an interface the descriptor lacks");
    ln = 0;
    sel_append(list, &ln, 1, 2, 0);
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_REFUSED,
             "an alternate the descriptor lacks");

    /* an entry too small for its alternate's endpoints */
    ln = 0;
    sel_append(list, &ln, 1, 1, 1);
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_REFUSED,
             "an entry too small for its alternate's endpoints");

    /* an interface of 32 or more */
    ln = 0;
    sel_append(list, &ln, 32, 0, 0);
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_REFUSED,
             "an interface of 32 or more");

    /* a descriptor short of its fixed part, or of another type */
    ln = 0;
    sel_append(list, &ln, 0, 0, 1);
    cfg[0] = 8;
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_REFUSED,
             "a descriptor short of its fixed part");
    cfgLen = ecm_cfg(cfg);
    cfg[1] = 1;
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_REFUSED,
             "a descriptor of another type");

    /* wTotalLength not the length given, over it, or below 9 */
    cfgLen = ecm_cfg(cfg);
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen + 1, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_REFUSED,
             "wTotalLength not the length given");
    /* wTotalLength over the bound: the descriptor claims 0xFFFF, more than
       the buffer the caller gave (its field is 16 bits, so 0xFFFF is its
       largest value; the walk's > RDCU_EHCI_SEL_TOTAL_MAX guard is
       defensive) */
    cfg[2] = 0xFF;
    cfg[3] = 0xFF;
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_REFUSED,
             "wTotalLength over the length given");
    cfgLen = ecm_cfg(cfg);
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, 8, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_REFUSED,
             "a length below 9");

    /* Shared endpoint addresses are refused before closing old handles. */
    ln = 0;
    sel_append(list, &ln, 0, 0, 1);
    sel_append(list, &ln, 0, 0, 1);
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_REFUSED,
             "repeated pair names an endpoint twice");
    ln = 0;
    sel_append(list, &ln, 0, 0, 1);
    sel_append(list, &ln, 1, 1, 2);
    cfg[45] = 0x81;
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_REFUSED,
             "different pairs share an endpoint address");
    cfg[45] = 0x01;
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_OK,
             "same endpoint number in opposite directions accepted");
    cfg[52] = 0x01;
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_REFUSED,
             "duplicate endpoints within one pair refused");
    cfg[45] = 0;
    cfg[52] = 0x80;
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_OK,
             "endpoint zero excluded from overlap check");
    cfgLen = ecm_cfg(cfg);
    /* Interface 1 alternate 0 has no endpoints. */
    ln = 0;
    for (i = 0; i < 256; i++) {
        sel_append(list, &ln, 1, 0, 0);
        if (i == 32 || i == 254) {
            CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_OK,
                     "endpoint-free entries accepted");
            CHECK_EQ(s.Count, i + 1, "all endpoint-free pairs retained");
        }
    }
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, cfgLen, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_REFUSED,
             "a 256th entry refused");

    /* A descriptor of 1 byte ends the core's walk (UsbNextDesc): an
       interface after it is not found by the core, so the walk refuses it
       before any handle is closed. 19 bytes: the header, a byte 1, then an
       endpoint-free interface 0.0. */
    memset(cfg, 0, sizeof(cfg));
    cfg[0] = 9; cfg[1] = 2; cfg[2] = 19; cfg[3] = 0; cfg[4] = 1; cfg[5] = 1;
    cfg[9] = 1;
    cfg[10] = 9; cfg[11] = 4; cfg[12] = 0; cfg[13] = 0; cfg[14] = 0;
    ln = 0;
    sel_append(list, &ln, 0, 0, 0);
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, 19, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_REFUSED,
             "an interface after a 1-byte descriptor refused, as the core cannot find it");
    cfg[9] = 9; cfg[10] = 4; cfg[11] = 0; cfg[12] = 0; cfg[13] = 0; cfg[14] = 0;
    cfg[2] = 18;
    CHECK_EQ(RdcuEhciSelectWalk(&s, cfg, 18, list, ln, SEL_FIXED, SEL_PIPEBYTES), RDCU_EHCI_SEL_OK,
             "the same interface with the byte dropped accepted");
}

static void test_ghost_urb(void)
{
    ULONG f;

    CHECK_EQ(RdcuEhciGhostUrb(0x0000), RDCU_EHCI_GHOST_SELECT, "SELECT_CONFIGURATION: answered from the copy");
    CHECK_EQ(RdcuEhciGhostUrb(0x0009), RDCU_EHCI_GHOST_HOLD, "bulk or interrupt: held");
    CHECK_EQ(RdcuEhciGhostUrb(0x000A), RDCU_EHCI_GHOST_HOLD, "isochronous: held");
    CHECK_EQ(RdcuEhciGhostUrb(0x0002), RDCU_EHCI_GHOST_ABORT, "ABORT_PIPE: the held ended");
    CHECK_EQ(RdcuEhciGhostUrb(0x001E), RDCU_EHCI_GHOST_ABORT, "reset pipe and clear stall");
    CHECK_EQ(RdcuEhciGhostUrb(0x0030), RDCU_EHCI_GHOST_ABORT, "sync reset pipe");
    CHECK_EQ(RdcuEhciGhostUrb(0x0031), RDCU_EHCI_GHOST_ABORT, "sync clear stall");
    CHECK_EQ(RdcuEhciGhostUrb(0x0008), RDCU_EHCI_GHOST_CONTROL, "a control transfer: its setup decides");
    CHECK_EQ(RdcuEhciGhostUrb(0x000B), RDCU_EHCI_GHOST_CONTROL, "GET_DESCRIPTOR_FROM_DEVICE");
    CHECK_EQ(RdcuEhciGhostUrb(0x0001), RDCU_EHCI_GHOST_REFUSE, "SELECT_INTERFACE: refused, as rdcuxhci.sys's ghost");
    CHECK_EQ(RdcuEhciGhostUrb(0x001B), RDCU_EHCI_GHOST_REFUSE, "a class request to an interface: refused");
    CHECK_EQ(RdcuEhciGhostUrb(0x0028), RDCU_EHCI_GHOST_REFUSE, "GET_DESCRIPTOR_FROM_INTERFACE: refused");
    for (f = 0; f < 0x40; f++) {
        int k = RdcuEhciGhostUrb(f);
        CHECK(k == RDCU_EHCI_GHOST_REFUSE || f == 0 || f == 2 || f == 8 || f == 9 || f == 0x0A || f == 0x0B ||
              f == 0x1E || f == 0x30 || f == 0x31, "every other function refused");
    }
}

static UCHAR DdA[18] = { 18, 1, 0x00, 0x02, 0, 0, 0, 64, 0x27, 0x06, 0x01, 0x00, 0x00, 0x00, 1, 2, 3, 1 };
static UCHAR DdB[18];
static UCHAR CfA[48];
static UCHAR CfB[48];

/* Two equal identities, each in its own copies, a keyboard's. */
static void devid_pair(RDCU_EHCI_DEVID *K, RDCU_EHCI_DEVID *F)
{
    ULONG n = 9;

    iface(CfA, &n, 0, 3, 1);
    iface(CfA, &n, 1, 3, 1);
    config_close(CfA, n, 2);
    memcpy(CfB, CfA, sizeof(CfA));
    memcpy(DdB, DdA, sizeof(DdA));
    K->DevDesc = DdA;
    K->Config = CfA;
    K->ConfigLen = n;
    K->ConfigValue = 1;
    K->Speed = 2;
    K->Product = "QEMU USB Keyboard";
    K->Serial = "68284-0000:00:07.0-1";
    K->Mfg = "QEMU";
    *F = *K;
    F->DevDesc = DdB;
    F->Config = CfB;
}

static void test_same_device(void)
{
    RDCU_EHCI_DEVID k, f;
    ULONG i;
    char longA[80], longB[80];

    devid_pair(&k, &f);
    CHECK_EQ(k.ConfigLen, 41, "the test's configuration: 41 bytes");
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 1, "equal copies: the same device");
    for (i = 0; i < 18; i++) {
        devid_pair(&k, &f);
        DdB[i] ^= 0x10;
        CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "a device descriptor byte differs: another device");
    }
    for (i = 0; i < 41; i++) {
        devid_pair(&k, &f);
        CfB[i] ^= 0x01;
        CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "a configuration byte differs: another device");
    }
    devid_pair(&k, &f);
    CfB[41] ^= 0x01;
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 1, "a byte past the configuration's length is not read");
    devid_pair(&k, &f);
    f.ConfigLen = 40;
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "a configuration of another length: another device");
    devid_pair(&k, &f);
    f.ConfigValue = 2;
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "another configuration chosen: another device");
    devid_pair(&k, &f);
    f.Speed = 1;
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "another speed: another device");
    devid_pair(&k, &f);
    f.Product = "QEMU USB Keyboarc";
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "another product string: another device");
    devid_pair(&k, &f);
    f.Product = "QEMU USB Keyboard2";
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "a longer product string: another device");
    devid_pair(&k, &f);
    f.Product = "QEMU USB Keyboar";
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "a shorter product string: another device");
    devid_pair(&k, &f);
    f.Serial = "68284-0000:00:07.0-2";
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "another serial number: another device");
    devid_pair(&k, &f);
    f.Mfg = "qemu";
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "another manufacturer string, by case alone: another device");
    devid_pair(&k, &f);
    k.Mfg = 0;
    f.Mfg = "";
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 1, "a NULL string reads as empty");
    devid_pair(&k, &f);
    f.Mfg = 0;
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "a NULL string is not a non-empty one");
    devid_pair(&k, &f);
    memset(longA, 'A', sizeof(longA));
    memset(longB, 'A', sizeof(longB));
    longA[79] = 0;
    longB[79] = 0;
    longB[RDCU_EHCI_TEXT_MAX] = 'B';
    k.Product = longA;
    f.Product = longB;
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 1, "strings compared up to RDCU_EHCI_TEXT_MAX bytes");
    longB[RDCU_EHCI_TEXT_MAX - 1] = 'B';
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "the last byte compared counts");
    devid_pair(&k, &f);
    k.Config = 0;
    k.ConfigLen = 0;
    f.Config = 0;
    f.ConfigLen = 0;
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 1, "no configuration on either side (a hub's): the rest decides");
    devid_pair(&k, &f);
    k.Config = 0;
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "a length with no configuration kept: never the same");
    devid_pair(&k, &f);
    f.Config = 0;
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "a length with no configuration found: never the same");
    devid_pair(&k, &f);
    k.ConfigLen = 0xFFFFFFFFUL;
    k.Config = 0;
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "no copy kept (out of memory): never the same");
    devid_pair(&k, &f);
    f.DevDesc = 0;
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "no device descriptor found: never the same");
    devid_pair(&k, &f);
    k.DevDesc = 0;
    CHECK_EQ(RdcuEhciSameDevice(&k, &f), 0, "no device descriptor kept: never the same");
}

/* The START's wait, walked as rdcu_ehci_tree.c's DormantWait walks it: the
   device given back after Back ms (never when Back is 0xFFFFFFFF); the
   answer the loop ends with, and in *Waited the time it waited. */
static int dormant_walk(ULONG Back, ULONG *Waited)
{
    ULONG t = 0;
    int act;

    for (;;) {
        act = RdcuEhciDormantStart(t < Back, t, RDCU_EHCI_DORMANT_BOUND_MS);
        if (act != RDCU_EHCI_DSTART_WAIT) {
            break;
        }
        t += RDCU_EHCI_DORMANT_STEP_MS;
        if (t > 10 * RDCU_EHCI_DORMANT_BOUND_MS) {
            break;
        }
    }
    *Waited = t;
    return act;
}

static void test_dormant_start(void)
{
    ULONG w;

    CHECK_EQ(RdcuEhciDormantStart(0, 0, 10000), RDCU_EHCI_DSTART_ANSWER, "not dormant: answered at once");
    CHECK_EQ(RdcuEhciDormantStart(0, 20000, 10000), RDCU_EHCI_DSTART_ANSWER, "not dormant past the bound: answered");
    CHECK_EQ(RdcuEhciDormantStart(1, 0, 10000), RDCU_EHCI_DSTART_WAIT, "dormant: waits");
    CHECK_EQ(RdcuEhciDormantStart(1, 9999, 10000), RDCU_EHCI_DSTART_WAIT, "dormant below the bound: waits");
    CHECK_EQ(RdcuEhciDormantStart(1, 10000, 10000), RDCU_EHCI_DSTART_EXPIRE, "dormant at the bound: expired");
    CHECK_EQ(RdcuEhciDormantStart(1, 10001, 10000), RDCU_EHCI_DSTART_EXPIRE, "dormant past the bound: expired");
    CHECK_EQ(RDCU_EHCI_DORMANT_BOUND_MS, 10000, "the bound is rdcuxhci.sys's");
    CHECK(RDCU_EHCI_DORMANT_STEP_MS > 0 && RDCU_EHCI_DORMANT_STEP_MS < RDCU_EHCI_DORMANT_BOUND_MS,
          "a step below the bound");
    CHECK_EQ(dormant_walk(0, &w), RDCU_EHCI_DSTART_ANSWER, "given back before the START: answered");
    CHECK_EQ(w, 0, "  with no wait");
    CHECK_EQ(dormant_walk(1200, &w), RDCU_EHCI_DSTART_ANSWER, "given back during the wait: answered");
    CHECK_EQ(w, 1200, "  at the first poll after it");
    CHECK_EQ(dormant_walk(0xFFFFFFFFUL, &w), RDCU_EHCI_DSTART_EXPIRE, "never given back: expired");
    CHECK_EQ(w, RDCU_EHCI_DORMANT_BOUND_MS, "  at the bound");
}

/* Issue 0022: a list moved entry by entry. The lists are walked with a
   bound, so a corrupted one ends the walk instead of looping. */
static void link_init(RDCU_EHCI_LINK *H)
{
    H->Flink = H;
    H->Blink = H;
}

static void link_tail(RDCU_EHCI_LINK *H, RDCU_EHCI_LINK *E)
{
    E->Flink = H;
    E->Blink = H->Blink;
    H->Blink->Flink = E;
    H->Blink = E;
}

/* The entries of H in order into Out, at most Max; -1 when a walk forward
   and back does not close on H within the bound or meets another head. */
static int link_walk(RDCU_EHCI_LINK *H, RDCU_EHCI_LINK *Other, RDCU_EHCI_LINK **Out, int Max)
{
    RDCU_EHCI_LINK *e;
    int n = 0;

    for (e = H->Flink; e != H; e = e->Flink) {
        if (n >= Max || e == Other || e->Flink->Blink != e) {
            return -1;
        }
        Out[n++] = e;
    }
    if (H->Blink != (n ? Out[n - 1] : H)) {
        return -1;
    }
    return n;
}

static void test_link_move(void)
{
    RDCU_EHCI_LINK to, from, e[4], x;
    RDCU_EHCI_LINK *got[8];
    int k, i;

    for (k = 0; k <= 4; k++) {
        link_init(&to);
        link_init(&from);
        link_init(&x);
        link_tail(&to, &x);
        for (i = 0; i < k; i++) {
            link_tail(&from, &e[i]);
        }
        RdcuEhciLinkAppendAll(&to, &from);
        CHECK_EQ(link_walk(&from, &to, got, 8), 0, "the source list left empty and whole");
        CHECK_EQ(link_walk(&to, &from, got, 8), k + 1, "every entry moved once, the source's head not among them");
        if (link_walk(&to, &from, got, 8) == k + 1) {
            CHECK(got[0] == &x, "  the entry there before stays first");
            for (i = 0; i < k; i++) {
                CHECK(got[i + 1] == &e[i], "  the moved entries in their order");
            }
        }
    }
}

static void test_split(void)
{
    UCHAR d[18];
    UCHAR c[128];
    UCHAR fc[128];
    XHCI_FUNC_SET set;
    ULONG n;
    ULONG total = 0;
    UCHAR setup[8];
    char id[XHCI_INSTANCE_ID_BYTES];
    ULONG used = 0;

    /* a keyboard and a disk in one device of class 0: two functions */
    device_desc(d, 0, 0, 0);
    n = 9;
    iface(c, &n, 0, 3, 1);
    iface(c, &n, 1, 8, 6);
    config_close(c, n, 2);
    CHECK_EQ(XhciFuncSplit(d, c, n, &set), XHCI_FUNC_OK, "a composite of two interfaces is split");
    CHECK_EQ(set.Count, 2, "into two functions");
    CHECK_EQ(set.Func[0].FirstInterface, 0, "the first at interface 0");
    CHECK_EQ(set.Func[0].Class, 3, "a HID function");
    CHECK_EQ(set.Func[1].InterfaceMask, 2UL, "the second owns interface 1 alone");
    CHECK_EQ(set.Func[1].Class, 8, "a storage function");
    CHECK_EQ(XhciFuncConfig(c, n, &set.Func[1], fc, sizeof(fc), &total), XHCI_FUNC_OK, "the second's own configuration");
    CHECK_EQ(total, 9UL + 16UL, "its header and its interface alone");
    CHECK_EQ(fc[4], 1, "one interface in it");

    /* the sibling's interface is refused to a function, its own allowed */
    setup[0] = 0x81; setup[1] = 6; setup[2] = 0; setup[3] = 0x22; setup[4] = 1; setup[5] = 0; setup[6] = 64; setup[7] = 0;
    CHECK_EQ(XhciFuncSetupAllowed(setup, set.Func[0].InterfaceMask, set.Func[0].DeviceMask), 0,
             "a request to the sibling's interface");
    setup[4] = 0;
    CHECK_EQ(XhciFuncSetupAllowed(setup, set.Func[0].InterfaceMask, set.Func[0].DeviceMask), 1,
             "a request to its own interface");

    /* an association groups two video interfaces; device class EF/02/01 */
    device_desc(d, 0xEF, 2, 1);
    n = 9;
    c[n + 0] = 8; c[n + 1] = 0x0B; c[n + 2] = 0; c[n + 3] = 2; c[n + 4] = 0x0E; c[n + 5] = 3; c[n + 6] = 0; c[n + 7] = 0;
    n += 8;
    iface(c, &n, 0, 0x0E, 1);
    iface(c, &n, 1, 0x0E, 2);
    iface(c, &n, 2, 0x01, 1);
    config_close(c, n, 3);
    CHECK_EQ(XhciFuncSplit(d, c, n, &set), XHCI_FUNC_OK, "a composite with an association is split");
    CHECK_EQ(set.Count, 2, "into the association's function and the one after");
    CHECK_EQ(set.Func[0].InterfaceMask, 3UL, "the association's two interfaces together");
    CHECK_EQ(set.Func[0].Class, 0x0E, "its class the association's");
    CHECK_EQ(set.Func[1].FirstInterface, 2, "the next function at interface 2");

    /* a device of one interface stays whole */
    device_desc(d, 0, 0, 0);
    n = 9;
    iface(c, &n, 0, 8, 6);
    config_close(c, n, 1);
    CHECK_EQ(XhciFuncSplit(d, c, n, &set), XHCI_FUNC_NO_SPLIT, "one interface: the whole device");

    /* instance ids (question 242) */
    CHECK_EQ(XhciFuncInstanceId(NULL, 3, XHCI_INSTANCE_NO_MI, 0, id, sizeof(id), &used), XHCI_FUNC_OK, "no serial");
    CHECK_EQ(strcmp(id, "3"), 0, "the port on the parent, in decimal");
    CHECK_EQ(XhciFuncInstanceId(NULL, 12, 1, 0, id, sizeof(id), &used), XHCI_FUNC_OK, "a function, no serial");
    CHECK_EQ(strcmp(id, "1201"), 0, "the port, then the function's first interface in hex");
    CHECK_EQ(XhciFuncInstanceId("AB12", 3, XHCI_INSTANCE_NO_MI, 0, id, sizeof(id), &used), XHCI_FUNC_OK, "a serial");
    CHECK_EQ(strcmp(id, "AB12"), 0, "the serial number alone");
}

/* ---- The controller FDO's power path (design record 0015, section 5.4) ---- */

/* Steps[0..N) are the list Want, which ends in 0. */
static int PlanIs(const RDCU_EHCI_U8 *Steps, int N, const RDCU_EHCI_U8 *Want)
{
    int i;

    for (i = 0; i < N; i++) {
        if (Want[i] == 0 || Steps[i] != Want[i]) {
            return 0;
        }
    }
    return Want[N] == 0;
}

/* The index of Step in Steps[0..N), or -1. */
static int StepAt(const RDCU_EHCI_U8 *Steps, int N, RDCU_EHCI_U8 Step)
{
    int i;

    for (i = 0; i < N; i++) {
        if (Steps[i] == Step) {
            return i;
        }
    }
    return -1;
}

/* The S-state to D-state choice (section 5.4.2; question 290). */
static void test_sleep_dstate(void)
{
    RDCU_EHCI_U32 t[RDCU_EHCI_S_MAX + 1];      /* one past the table, read by no answer */
    RDCU_EHCI_U32 i;

    for (i = 0; i <= RDCU_EHCI_S_MAX; i++) {
        t[i] = RDCU_EHCI_D_UNSPEC;
    }
    t[RDCU_EHCI_S_WORKING] = RDCU_EHCI_D0;
    t[RDCU_EHCI_S_SLEEP1] = RDCU_EHCI_D1;
    t[RDCU_EHCI_S_SLEEP1 + 1] = RDCU_EHCI_D2;
    t[RDCU_EHCI_S_SLEEP3] = RDCU_EHCI_D0;
    t[RDCU_EHCI_S_HIBERNATE] = 9;
    t[RDCU_EHCI_S_SHUTDOWN] = RDCU_EHCI_D3;
    t[RDCU_EHCI_S_UNSPEC] = RDCU_EHCI_D1;
    t[RDCU_EHCI_S_MAX] = RDCU_EHCI_D2;
    CHECK_EQ(RdcuEhciSleepDState(RDCU_EHCI_S_WORKING, t), RDCU_EHCI_D0, "S0: D0");
    CHECK_EQ(RdcuEhciSleepDState(RDCU_EHCI_S_SLEEP1, t), RDCU_EHCI_D1, "S1: D1 as the PDO gives it");
    CHECK_EQ(RdcuEhciSleepDState(RDCU_EHCI_S_SLEEP1 + 1, t), RDCU_EHCI_D2, "S2: D2 as the PDO gives it");
    CHECK_EQ(RdcuEhciSleepDState(RDCU_EHCI_S_SLEEP3, t), RDCU_EHCI_D3, "S3: D0 given for a sleeping state reads D3");
    CHECK_EQ(RdcuEhciSleepDState(RDCU_EHCI_S_HIBERNATE, t), RDCU_EHCI_D3, "S4: a value out of range reads D3");
    CHECK_EQ(RdcuEhciSleepDState(RDCU_EHCI_S_SHUTDOWN, t), RDCU_EHCI_D3, "S5: D3 as given");
    t[RDCU_EHCI_S_SHUTDOWN] = RDCU_EHCI_D_UNSPEC;
    CHECK_EQ(RdcuEhciSleepDState(RDCU_EHCI_S_SHUTDOWN, t), RDCU_EHCI_D3, "unspecified reads D3");
    CHECK_EQ(RdcuEhciSleepDState(RDCU_EHCI_S_UNSPEC, t), RDCU_EHCI_D3, "an unspecified system state reads D3, not its row");
    CHECK_EQ(RdcuEhciSleepDState(RDCU_EHCI_S_MAX, t), RDCU_EHCI_D3, "PowerSystemMaximum reads D3, no read past the table");
    CHECK_EQ(RdcuEhciSleepDState(RDCU_EHCI_S_MAX + 5, t), RDCU_EHCI_D3, "a system state far out of range reads D3");
}

/* Every row of section 5.4.2's first table. */
static void test_power_action(void)
{
    const RDCU_EHCI_U32 S = RDCU_EHCI_T_SYSTEM, D = RDCU_EHCI_T_DEVICE, SET = RDCU_EHCI_MN_SET;
    RDCU_EHCI_U32 st;

    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, RDCU_EHCI_MN_QUERY, S, RDCU_EHCI_S_SLEEP3), RDCU_EHCI_PA_QUERY, "a system query for S3: its device query made (question 414)");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, RDCU_EHCI_MN_QUERY, S, RDCU_EHCI_S_SLEEP1), RDCU_EHCI_PA_QUERY, "a system query for S1: its device query");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, RDCU_EHCI_MN_QUERY, S, RDCU_EHCI_S_SHUTDOWN), RDCU_EHCI_PA_QUERY, "a system query for S5: its device query");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, RDCU_EHCI_MN_QUERY, S, RDCU_EHCI_S_WORKING), RDCU_EHCI_PA_PASS, "a system query for S0: passed");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, RDCU_EHCI_MN_QUERY, S, RDCU_EHCI_S_MAX), RDCU_EHCI_PA_PASS, "a system query out of range: passed");
    CHECK_EQ(RdcuEhciPowerAction(0, RDCU_EHCI_D0, RDCU_EHCI_MN_QUERY, S, RDCU_EHCI_S_SLEEP3), RDCU_EHCI_PA_PASS, "a system query, not started: passed");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, RDCU_EHCI_MN_QUERY, D, RDCU_EHCI_D3), RDCU_EHCI_PA_PASS, "a device query: passed");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, RDCU_EHCI_MN_WAIT_WAKE, S, 0), RDCU_EHCI_PA_PASS, "a wait-wake request: passed");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, RDCU_EHCI_MN_SEQUENCE, S, 0), RDCU_EHCI_PA_PASS, "a power sequence request: passed");
    for (st = RDCU_EHCI_S_SLEEP1; st <= RDCU_EHCI_S_HIBERNATE; st++) {
        CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, SET, S, st), RDCU_EHCI_PA_SLEEP, "S1 to S4 started: held, a device request");
    }
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, SET, S, RDCU_EHCI_S_SHUTDOWN), RDCU_EHCI_PA_SHUTDOWN, "S5: the stop, not the suspend");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D3, SET, S, RDCU_EHCI_S_WORKING), RDCU_EHCI_PA_WAKE, "S0: down with a completion routine");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, SET, S, RDCU_EHCI_S_UNSPEC), RDCU_EHCI_PA_PASS, "an unspecified system state: passed");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, SET, S, RDCU_EHCI_S_MAX), RDCU_EHCI_PA_PASS, "a system state out of range: passed");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, SET, D, RDCU_EHCI_D1), RDCU_EHCI_PA_SUSPEND, "D1 from D0: the suspend");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, SET, D, RDCU_EHCI_D2), RDCU_EHCI_PA_SUSPEND, "D2 from D0: the suspend");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, SET, D, RDCU_EHCI_D3), RDCU_EHCI_PA_SUSPEND, "D3 from D0: the suspend");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D3, SET, D, RDCU_EHCI_D0), RDCU_EHCI_PA_RESUME, "D0 from D3: the resume");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D1, SET, D, RDCU_EHCI_D0), RDCU_EHCI_PA_RESUME, "D0 from D1: the resume");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D3, SET, D, RDCU_EHCI_D2), RDCU_EHCI_PA_RECORD, "D3 then D2: recorded only");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D3, SET, D, RDCU_EHCI_D3), RDCU_EHCI_PA_RECORD, "D3 when D3: recorded only");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, SET, D, RDCU_EHCI_D0), RDCU_EHCI_PA_RECORD, "D0 when D0: recorded only");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, SET, D, RDCU_EHCI_D_UNSPEC), RDCU_EHCI_PA_PASS, "an unspecified device state: passed");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, SET, D, 5), RDCU_EHCI_PA_PASS, "a device state out of range: passed");
    CHECK_EQ(RdcuEhciPowerAction(1, RDCU_EHCI_D0, SET, 7, RDCU_EHCI_D3), RDCU_EHCI_PA_PASS, "a type out of range: passed");
    CHECK_EQ(RdcuEhciPowerAction(0, RDCU_EHCI_D0, SET, S, RDCU_EHCI_S_SLEEP3), RDCU_EHCI_PA_PASS, "not started: a system request passed");
    CHECK_EQ(RdcuEhciPowerAction(0, RDCU_EHCI_D0, SET, S, RDCU_EHCI_S_SHUTDOWN), RDCU_EHCI_PA_PASS, "not started: S5 passed, no stop");
    CHECK_EQ(RdcuEhciPowerAction(0, RDCU_EHCI_D0, SET, S, RDCU_EHCI_S_WORKING), RDCU_EHCI_PA_PASS, "not started: S0 passed");
    CHECK_EQ(RdcuEhciPowerAction(0, RDCU_EHCI_D0, SET, D, RDCU_EHCI_D3), RDCU_EHCI_PA_RECORD, "not started: D3 recorded, no suspend");
    CHECK_EQ(RdcuEhciPowerAction(0, RDCU_EHCI_D3, SET, D, RDCU_EHCI_D0), RDCU_EHCI_PA_RECORD, "not started: D0 recorded, no resume");
    /* the work items: every action that waits is pended, never made in the dispatch */
    CHECK_EQ(RdcuEhciPowerPends(RDCU_EHCI_PA_PASS), 0, "a pass is not pended");
    CHECK_EQ(RdcuEhciPowerPends(RDCU_EHCI_PA_RECORD), 0, "a record is not pended");
    CHECK_EQ(RdcuEhciPowerPends(RDCU_EHCI_PA_SLEEP), 1, "S1 to S4 pended");
    CHECK_EQ(RdcuEhciPowerPends(RDCU_EHCI_PA_SHUTDOWN), 1, "S5 pended, its stop in a work item");
    CHECK_EQ(RdcuEhciPowerPends(RDCU_EHCI_PA_WAKE), 1, "S0 pended");
    CHECK_EQ(RdcuEhciPowerPends(RDCU_EHCI_PA_SUSPEND), 1, "the suspend pended, made in a work item");
    CHECK_EQ(RdcuEhciPowerPends(RDCU_EHCI_PA_RESUME), 1, "the resume pended, made in a work item");
}

/* One PoStartNextPowerIrp per request, at the place section 5.4.2's second
   table names: each path's walk through the driver's places, as the
   section describes it, has exactly one place that calls it, and that
   place comes no later than the place the request leaves the FDO from
   (the walk's last). */
typedef struct _SN_WALK {
    int         Path;
    int         Owner;
    int         Places[6];      /* ends in 0 */
    const char *What;
} SN_WALK;

static void test_start_next(void)
{
    static const SN_WALK walks[] = {
        { RDCU_EHCI_PATH_PASS, RDCU_EHCI_AT_DISPATCH,
          { RDCU_EHCI_AT_DISPATCH, 0 }, "a request passed down or recorded" },
        { RDCU_EHCI_PATH_SX, RDCU_EHCI_AT_DCALLBACK,
          { RDCU_EHCI_AT_DISPATCH, RDCU_EHCI_AT_DCALLBACK, RDCU_EHCI_AT_SYS_ITEM, 0 }, "S1 to S4, the device request made" },
        { RDCU_EHCI_PATH_SX, RDCU_EHCI_AT_DCALLBACK,
          { RDCU_EHCI_AT_DISPATCH, RDCU_EHCI_AT_DCALLBACK, RDCU_EHCI_AT_SYS_ITEM, 0 },
          "S5, the device request made from the dispatch, the stop at it" },
        { RDCU_EHCI_PATH_S14_NOREQ, RDCU_EHCI_AT_DISPATCH_FAIL,
          { RDCU_EHCI_AT_DISPATCH, RDCU_EHCI_AT_DISPATCH_FAIL, RDCU_EHCI_AT_SYS_ITEM, 0 }, "S1 to S4, no device request" },
        { RDCU_EHCI_PATH_S5_NOREQ, RDCU_EHCI_AT_DISPATCH_FAIL,
          { RDCU_EHCI_AT_DISPATCH, RDCU_EHCI_AT_DISPATCH_FAIL, RDCU_EHCI_AT_SYS_ITEM, 0 },
          "S5, no device request: the stop in the system work item" },
        { RDCU_EHCI_PATH_S0, RDCU_EHCI_AT_DCALLBACK,
          { RDCU_EHCI_AT_DISPATCH, RDCU_EHCI_AT_SCOMPLETION, RDCU_EHCI_AT_DCALLBACK, RDCU_EHCI_AT_SYS_ITEM, 0 }, "S0, D0 requested" },
        { RDCU_EHCI_PATH_S0_NOD0, RDCU_EHCI_AT_SCOMPLETION,
          { RDCU_EHCI_AT_DISPATCH, RDCU_EHCI_AT_SCOMPLETION, RDCU_EHCI_AT_SYS_ITEM, 0 }, "S0, no D0" },
        { RDCU_EHCI_PATH_SUSPEND, RDCU_EHCI_AT_DEV_ITEM,
          { RDCU_EHCI_AT_DISPATCH, RDCU_EHCI_AT_DEV_ITEM, 0 }, "the suspend, every outcome" },
        { RDCU_EHCI_PATH_RESUME, RDCU_EHCI_AT_DCOMPLETION,
          { RDCU_EHCI_AT_DISPATCH, RDCU_EHCI_AT_DCOMPLETION, RDCU_EHCI_AT_DEV_ITEM, 0 }, "the resume, every outcome" },
        { RDCU_EHCI_PATH_SQ, RDCU_EHCI_AT_DCALLBACK,
          { RDCU_EHCI_AT_DISPATCH, RDCU_EHCI_AT_DCALLBACK, RDCU_EHCI_AT_SYS_ITEM, 0 }, "a system query, its device query made" },
        { RDCU_EHCI_PATH_SQ_NOREQ, RDCU_EHCI_AT_DISPATCH_FAIL,
          { RDCU_EHCI_AT_DISPATCH, RDCU_EHCI_AT_DISPATCH_FAIL, 0 }, "a system query, no device query" }
    };
    int w;
    int place;

    for (w = 0; w < (int)(sizeof(walks) / sizeof(walks[0])); w++) {
        int calls = 0;
        int at = -1;
        int last = 0;
        int i;

        for (i = 0; walks[w].Places[i] != 0; i++) {
            if (RdcuEhciStartNextHere(walks[w].Path, walks[w].Places[i])) {
                calls++;
                at = i;
                CHECK_EQ(walks[w].Places[i], walks[w].Owner, walks[w].What);
            }
            last = i;
        }
        CHECK_EQ(calls, 1, walks[w].What);
        CHECK(at >= 0 && at <= last, walks[w].What);
    }
    /* a place a path never visits never answers for it, and no path
       outside the table has an owner */
    for (place = RDCU_EHCI_AT_DISPATCH; place <= RDCU_EHCI_AT_DCOMPLETION; place++) {
        CHECK_EQ(RdcuEhciStartNextHere(0, place), 0, "no owner for an unknown path");
        CHECK_EQ(RdcuEhciStartNextHere(RDCU_EHCI_PATH_SQ_NOREQ + 1, place), 0, "no owner past the table");
    }
    CHECK_EQ(RdcuEhciStartNextHere(RDCU_EHCI_PATH_RESUME, RDCU_EHCI_AT_DEV_ITEM), 0, "the resume's work item calls none");
    CHECK_EQ(RdcuEhciStartNextHere(RDCU_EHCI_PATH_S0, RDCU_EHCI_AT_SCOMPLETION), 0, "S0 with D0 requested: not in the completion routine");
}

/* At a device request to a low state: the stop at S5, the suspend
   otherwise (question 413). */
static void test_s5_held(void)
{
    const RDCU_EHCI_U32 S = RDCU_EHCI_T_SYSTEM, D = RDCU_EHCI_T_DEVICE, SET = RDCU_EHCI_MN_SET;
    RDCU_EHCI_U32 st;

    CHECK_EQ(RdcuEhciPowerActionHeld(1, RDCU_EHCI_D0, 1, SET, D, RDCU_EHCI_D3), RDCU_EHCI_PA_SHUTSTOP, "S5 held, D3 from D0: the core's stop, not the suspend");
    CHECK_EQ(RdcuEhciPowerActionHeld(1, RDCU_EHCI_D0, 1, SET, D, RDCU_EHCI_D1), RDCU_EHCI_PA_SHUTSTOP, "S5 held, D1 from D0: the stop");
    CHECK_EQ(RdcuEhciPowerActionHeld(1, RDCU_EHCI_D3, 1, SET, D, RDCU_EHCI_D3), RDCU_EHCI_PA_SHUTGONE, "S5 held, D3 when D3: the stop as gone, not recorded only");
    CHECK_EQ(RdcuEhciPowerActionHeld(1, RDCU_EHCI_D2, 1, SET, D, RDCU_EHCI_D3), RDCU_EHCI_PA_SHUTGONE, "S5 held, D3 from D2: the stop as gone");
    CHECK_EQ(RdcuEhciPowerActionHeld(0, RDCU_EHCI_D0, 1, SET, D, RDCU_EHCI_D3), RDCU_EHCI_PA_RECORD, "stopped for the shutdown already: recorded");
    CHECK_EQ(RdcuEhciPowerActionHeld(1, RDCU_EHCI_D3, 1, SET, D, RDCU_EHCI_D0), RDCU_EHCI_PA_RESUME, "D0 under S5: as the table");
    CHECK_EQ(RdcuEhciPowerActionHeld(1, RDCU_EHCI_D0, 1, RDCU_EHCI_MN_QUERY, D, RDCU_EHCI_D3), RDCU_EHCI_PA_PASS, "a device query under S5: passed");
    CHECK_EQ(RdcuEhciPowerActionHeld(1, RDCU_EHCI_D0, 0, SET, D, RDCU_EHCI_D3), RDCU_EHCI_PA_SUSPEND, "no S5 held: the suspend");
    CHECK_EQ(RdcuEhciPowerActionHeld(1, RDCU_EHCI_D3, 0, SET, D, RDCU_EHCI_D3), RDCU_EHCI_PA_RECORD, "no S5 held, D3 when D3: recorded");
    for (st = RDCU_EHCI_S_SLEEP1; st <= RDCU_EHCI_S_SHUTDOWN; st++) {
        CHECK_EQ(RdcuEhciPowerActionHeld(1, RDCU_EHCI_D0, 1, SET, S, st), RdcuEhciPowerAction(1, RDCU_EHCI_D0, SET, S, st), "a system request: as the table");
    }
    CHECK_EQ(RdcuEhciPowerPends(RDCU_EHCI_PA_SHUTSTOP), 1, "the S5 stop pended, made in the device work item");
    CHECK_EQ(RdcuEhciPowerPends(RDCU_EHCI_PA_SHUTGONE), 1, "the S5 stop as gone pended");
    CHECK_EQ(RdcuEhciPowerPends(RDCU_EHCI_PA_QUERY), 1, "a system query pended for its device query");
    /* the node FDOs' system requests (question 414) */
    CHECK_EQ(RdcuEhciNodeSysAction(1, RDCU_EHCI_MN_QUERY, RDCU_EHCI_S_SLEEP3), RDCU_EHCI_NODE_D3, "node, started: S3's query answered by a D3 query");
    CHECK_EQ(RdcuEhciNodeSysAction(1, RDCU_EHCI_MN_SET, RDCU_EHCI_S_SLEEP1), RDCU_EHCI_NODE_D3, "node, started: S1 set, D3 requested");
    CHECK_EQ(RdcuEhciNodeSysAction(1, RDCU_EHCI_MN_SET, RDCU_EHCI_S_HIBERNATE), RDCU_EHCI_NODE_D3, "node, started: S4 set, D3 requested");
    CHECK_EQ(RdcuEhciNodeSysAction(1, RDCU_EHCI_MN_SET, RDCU_EHCI_S_SHUTDOWN), RDCU_EHCI_NODE_PASS, "node, started: S5 passed");
    CHECK_EQ(RdcuEhciNodeSysAction(1, RDCU_EHCI_MN_QUERY, RDCU_EHCI_S_SHUTDOWN), RDCU_EHCI_NODE_PASS, "node, started: S5's query passed");
    CHECK_EQ(RdcuEhciNodeSysAction(1, RDCU_EHCI_MN_SET, RDCU_EHCI_S_WORKING), RDCU_EHCI_NODE_WAKE, "node, started: S0 set, D0 after");
    CHECK_EQ(RdcuEhciNodeSysAction(1, RDCU_EHCI_MN_QUERY, RDCU_EHCI_S_WORKING), RDCU_EHCI_NODE_PASS, "node, started: S0's query passed");
    CHECK_EQ(RdcuEhciNodeSysAction(1, RDCU_EHCI_MN_WAIT_WAKE, RDCU_EHCI_S_SLEEP3), RDCU_EHCI_NODE_PASS, "node: a wait-wake passed");
    CHECK_EQ(RdcuEhciNodeSysAction(1, RDCU_EHCI_MN_SET, RDCU_EHCI_S_MAX), RDCU_EHCI_NODE_PASS, "node: a state out of range passed");
    CHECK_EQ(RdcuEhciNodeSysAction(0, RDCU_EHCI_MN_QUERY, RDCU_EHCI_S_SLEEP3), RDCU_EHCI_NODE_PASS, "node, not started: S3's query passed unchanged");
    CHECK_EQ(RdcuEhciNodeSysAction(0, RDCU_EHCI_MN_SET, RDCU_EHCI_S_SLEEP3), RDCU_EHCI_NODE_PASS, "node, not started: S3 passed, no D3 requested");
    CHECK_EQ(RdcuEhciNodeSysAction(0, RDCU_EHCI_MN_SET, RDCU_EHCI_S_WORKING), RDCU_EHCI_NODE_PASS, "node, not started: S0 passed, no D0 requested");
    /* the stop's kind (question 415) */
    CHECK_EQ(RdcuEhciShutNoDevice(1, RDCU_EHCI_S_SHUTDOWN), 1, "Windows 95, 98, ME: S5 asks for no device request");
    CHECK_EQ(RdcuEhciShutNoDevice(0, RDCU_EHCI_S_SHUTDOWN), 0, "NT: S5 asks for it as before");
    CHECK_EQ(RdcuEhciShutNoDevice(1, RDCU_EHCI_S_SLEEP1), 0, "VMM, S1: asked for");
    CHECK_EQ(RdcuEhciShutNoDevice(1, RDCU_EHCI_S_HIBERNATE), 0, "VMM, S4: asked for");
    CHECK_EQ(RdcuEhciShutNoDevice(1, RDCU_EHCI_S_WORKING), 0, "VMM, S0: asked for");
    CHECK_EQ(RdcuEhciStopGone(0, RDCU_EHCI_D0), 0, "in D0: the ordinary stop");
    CHECK_EQ(RdcuEhciStopGone(1, RDCU_EHCI_D0), 1, "gone: as gone");
    CHECK_EQ(RdcuEhciStopGone(0, RDCU_EHCI_D3), 1, "in D3: as gone, no register reached");
    CHECK_EQ(RdcuEhciStopGone(0, RDCU_EHCI_D1), 1, "in D1: as gone");
    CHECK_EQ(RdcuEhciStopGone(0, RDCU_EHCI_D_UNSPEC), 1, "a state not known: as gone");
    /* the hand-back's points (section 5.3.1, questions 590 and 591) */
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_S5, 0, 0x00003206UL), 0, "S5, three companions: not handed back");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_S5, 0, 0x00001106UL), 0, "S5, one companion: not handed back");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_S5, 0, 0x00000006UL), 1, "S5, no companions: handed back");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_S5, 0, 0xFFFF0FFFUL), 1, "S5, N_CC 0 with other bits set: handed back");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_S5, 0, 0xFFFFFFFFUL), 0, "S5, HCSPARAMS all ones: as companions present");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_S5, 1, 0x00000006UL), 0, "S5, stopped as gone: not handed back");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_REMOVE, 0, 0x00000006UL), 1, "remove, no companions: handed back");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_REMOVE, 0, 0x00003206UL), 0, "remove, three companions: not handed back");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_REMOVE, 0, 0x00001106UL), 0, "remove, one companion: not handed back");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_REMOVE, 0, 0x00008F06UL), 0, "remove, N_CC 8: not handed back");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_REMOVE, 0, 0xFFFF0FFFUL), 1, "remove, N_CC 0 with other bits set: handed back");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_REMOVE, 0, 0xFFFFFFFFUL), 0, "remove, all ones: as companions present");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_REMOVE, 1, 0x00000006UL), 0, "remove, gone: not handed back");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_START_FAILED, 0, 0x00000006UL), 1, "failed start, no companions: handed back");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_START_FAILED, 0, 0x00003206UL), 0, "failed start, companions: not handed back");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_START_FAILED, 0, 0xFFFFFFFFUL), 0, "failed start, all ones: not handed back");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_STOP, 0, 0x00000006UL), 0, "a rebalance's stop: never");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_STOP, 0, 0x00003206UL), 0, "a rebalance's stop, companions: never");
    CHECK_EQ(RdcuEhciHandBack(RDCU_EHCI_HB_SURPRISE, 0, 0x00000006UL), 0, "a surprise removal: never");
    CHECK_EQ(RdcuEhciHandBack(0, 0, 0x00000006UL), 0, "no point named: never");
    /* the rundown (question 417) */
    CHECK_EQ(RdcuEhciRundownDrop(0), 1, "the last reference sets the event");
    CHECK_EQ(RdcuEhciRundownDrop(1), 0, "a reference left: no event");
    CHECK_EQ(RdcuEhciRundownDrop(2), 0, "two left: no event");
}

/* Every row of section 5.4.6's table for the suspend. */
static void test_suspend_plan(void)
{
    static const RDCU_EHCI_U8 sync[] = { RDCU_EHCI_STEP_SYNC, RDCU_EHCI_STEP_LOWER, 0 };
    static const RDCU_EHCI_U8 stopped[] = { RDCU_EHCI_STEP_RELEASE, RDCU_EHCI_STEP_LOWER, 0 };
    static const RDCU_EHCI_U8 dropLine[] = { RDCU_EHCI_STEP_DROP_LINE, RDCU_EHCI_STEP_LOG,
                                             RDCU_EHCI_STEP_LOWER, 0 };
    static const RDCU_EHCI_U8 other[] = { RDCU_EHCI_STEP_LOG, RDCU_EHCI_STEP_RELEASE,
                                          RDCU_EHCI_STEP_LOWER, 0 };
    static const int all[] = { RDCU_EHCI_R_OK, RDCU_EHCI_R_DMAKEPT, RDCU_EHCI_R_IO, RDCU_EHCI_R_NODEV,
                               RDCU_EHCI_R_BUSY, RDCU_EHCI_R_NOT_SUPPLIED, RDCU_EHCI_R_LOST, -1, -7, 3 };
    RDCU_EHCI_U8 s[RDCU_EHCI_STEPS_MAX];
    RDCU_EHCI_U32 f;
    int n;
    int i;

    n = RdcuEhciSuspendPlan(RDCU_EHCI_R_OK, s, RDCU_EHCI_STEPS_MAX, &f);
    CHECK(PlanIs(s, n, sync), "USB_OK: the synchronization, then the state lowered");
    CHECK_EQ(f, 0, "USB_OK: resumed at the wake, nothing reported");
    n = RdcuEhciSuspendPlan(RDCU_EHCI_R_DMAKEPT, s, RDCU_EHCI_STEPS_MAX, &f);
    CHECK(PlanIs(s, n, stopped), "USB_ERR_DMAKEPT: the stopped path before the state is lowered");
    CHECK_EQ(f, RDCU_EHCI_F_NORESUME | RDCU_EHCI_F_REPORT | RDCU_EHCI_F_KEEP, "USB_ERR_DMAKEPT: kept, no resume, reported at the wake");
    n = RdcuEhciSuspendPlan(RDCU_EHCI_R_IO, s, RDCU_EHCI_STEPS_MAX, &f);
    CHECK(PlanIs(s, n, stopped), "USB_ERR_IO: the stopped path");
    CHECK_EQ(f, RDCU_EHCI_F_NORESUME | RDCU_EHCI_F_REPORT, "USB_ERR_IO: no resume, reported, memory by the release");
    n = RdcuEhciSuspendPlan(RDCU_EHCI_R_NODEV, s, RDCU_EHCI_STEPS_MAX, &f);
    CHECK(PlanIs(s, n, stopped), "USB_ERR_NODEV: the stopped path");
    CHECK_EQ(f, RDCU_EHCI_F_NORESUME | RDCU_EHCI_F_REPORT | RDCU_EHCI_F_KEEP, "USB_ERR_NODEV: kept, no resume, reported");
    n = RdcuEhciSuspendPlan(RDCU_EHCI_R_BUSY, s, RDCU_EHCI_STEPS_MAX, &f);
    CHECK(PlanIs(s, n, dropLine), "USB_ERR_BUSY: the line dropped before lowering, nothing released");
    CHECK_EQ(f, RDCU_EHCI_F_NORESUME, "USB_ERR_BUSY: no resume, nothing reported");
    n = RdcuEhciSuspendPlan(RDCU_EHCI_R_NOT_SUPPLIED, s, RDCU_EHCI_STEPS_MAX, &f);
    CHECK(PlanIs(s, n, dropLine), "unsupported suspend drops the line before lowering power");
    CHECK_EQ(f, RDCU_EHCI_F_NORESUME, "unsupported suspend keeps the no-resume plan");
    n = RdcuEhciSuspendPlan(-7, s, RDCU_EHCI_STEPS_MAX, &f);
    CHECK(PlanIs(s, n, other), "an unexpected answer: logged and handled as USB_ERR_IO");
    CHECK_EQ(f, RDCU_EHCI_F_NORESUME | RDCU_EHCI_F_REPORT, "an unexpected answer: as USB_ERR_IO");
    /* no answer falls outside the table: the state is lowered last, the
       synchronization only after USB_OK, and the release on stopped paths
       before the state is lowered */
    for (i = 0; i < (int)(sizeof(all) / sizeof(all[0])); i++) {
        int low, rel;

        n = RdcuEhciSuspendPlan(all[i], s, RDCU_EHCI_STEPS_MAX, &f);
        low = StepAt(s, n, RDCU_EHCI_STEP_LOWER);
        rel = StepAt(s, n, RDCU_EHCI_STEP_RELEASE);
        CHECK(n >= 1 && low == n - 1, "the state lowered last, on every answer");
        CHECK((StepAt(s, n, RDCU_EHCI_STEP_SYNC) >= 0) == (all[i] == RDCU_EHCI_R_OK), "the synchronization after USB_OK alone");
        CHECK(rel < 0 || rel < low, "the release before the state is lowered");
        CHECK((StepAt(s, n, RDCU_EHCI_STEP_DROP_LINE) >= 0) ==
              (all[i] == RDCU_EHCI_R_NOT_SUPPLIED || all[i] == RDCU_EHCI_R_BUSY),
              "only a refused suspend drops the line");
        CHECK(StepAt(s, n, RDCU_EHCI_STEP_STOP_GONE) < 0, "the suspend's own stop is the core's: none here");
        CHECK(((f & RDCU_EHCI_F_NORESUME) != 0) == (all[i] != RDCU_EHCI_R_OK), "no resume after any answer but USB_OK");
    }
    n = RdcuEhciSuspendPlan(RDCU_EHCI_R_DMAKEPT, s, 1, &f);
    CHECK_EQ(n, 1, "no step written past Max");
}

/* Every row of section 5.4.6's table for the resume. */
static void test_resume_plan(void)
{
    static const RDCU_EHCI_U8 none[] = { 0 };
    static const RDCU_EHCI_U8 stopped[] = { RDCU_EHCI_STEP_RELEASE, 0 };
    static const RDCU_EHCI_U8 other[] = { RDCU_EHCI_STEP_LOG, RDCU_EHCI_STEP_RELEASE, 0 };
    static const RDCU_EHCI_U8 gone[] = { RDCU_EHCI_STEP_STOP_GONE, RDCU_EHCI_STEP_RELEASE, 0 };
    RDCU_EHCI_U8 s[RDCU_EHCI_STEPS_MAX];
    RDCU_EHCI_U32 f;
    int n;

    n = RdcuEhciResumePlan(RDCU_EHCI_R_OK, s, RDCU_EHCI_STEPS_MAX, &f);
    CHECK(PlanIs(s, n, none) && f == 0, "USB_OK: nothing more");
    n = RdcuEhciResumePlan(RDCU_EHCI_R_LOST, s, RDCU_EHCI_STEPS_MAX, &f);
    CHECK(PlanIs(s, n, none) && f == RDCU_EHCI_F_RESTART, "USB_ERR_LOST: the restart alone, made by the driver");
    n = RdcuEhciResumePlan(RDCU_EHCI_R_DMAKEPT, s, RDCU_EHCI_STEPS_MAX, &f);
    CHECK(PlanIs(s, n, stopped), "USB_ERR_DMAKEPT: the stopped path");
    CHECK_EQ(f, RDCU_EHCI_F_REPORT | RDCU_EHCI_F_KEEP, "USB_ERR_DMAKEPT: kept, reported");
    n = RdcuEhciResumePlan(RDCU_EHCI_R_NODEV, s, RDCU_EHCI_STEPS_MAX, &f);
    CHECK(PlanIs(s, n, stopped), "USB_ERR_NODEV: the stopped path");
    CHECK_EQ(f, RDCU_EHCI_F_REPORT | RDCU_EHCI_F_KEEP, "USB_ERR_NODEV: kept, reported");
    n = RdcuEhciResumePlan(RDCU_EHCI_R_IO, s, RDCU_EHCI_STEPS_MAX, &f);
    CHECK(PlanIs(s, n, stopped), "USB_ERR_IO: the stopped path");
    CHECK_EQ(f, RDCU_EHCI_F_REPORT, "USB_ERR_IO: reported, memory by the release");
    n = RdcuEhciResumePlan(RDCU_EHCI_R_BUSY, s, RDCU_EHCI_STEPS_MAX, &f);
    CHECK(PlanIs(s, n, other) && f == RDCU_EHCI_F_REPORT, "USB_ERR_BUSY: logged, as USB_ERR_IO");
    n = RdcuEhciResumePlan(4, s, RDCU_EHCI_STEPS_MAX, &f);
    CHECK(PlanIs(s, n, other) && f == RDCU_EHCI_F_REPORT, "an unexpected answer: logged, as USB_ERR_IO");
    n = RdcuEhciGonePlan(s, RDCU_EHCI_STEPS_MAX, &f);
    CHECK(PlanIs(s, n, gone), "gone: the stop with no register read, then the release");
    CHECK_EQ(f, RDCU_EHCI_F_REPORT | RDCU_EHCI_F_KEEP, "gone: memory kept, reported");
}

/* The D0 gate and the wake with no D0 (sections 5.4.2, 5.4.4 step 2 and
   5.4.6; question 298). */
static void test_wake_gate(void)
{
    const RDCU_EHCI_U32 rep = RDCU_EHCI_F_NORESUME | RDCU_EHCI_F_REPORT;

    CHECK_EQ(RdcuEhciWakeGate(1, 1, 0, 0), RDCU_EHCI_WAKE_RESUME, "D0 below, suspended: the header, then the resume");
    CHECK_EQ(RdcuEhciWakeGate(0, 1, 0, 0), RDCU_EHCI_WAKE_GONE, "D0 failed below, suspended: stopped as gone, no header, no resume");
    CHECK_EQ(RdcuEhciWakeGate(1, 0, 0, rep | RDCU_EHCI_F_KEEP), RDCU_EHCI_WAKE_REPORT, "after a suspend that kept its memory: no resume, reported");
    CHECK_EQ(RdcuEhciWakeGate(0, 0, 0, rep), RDCU_EHCI_WAKE_REPORT, "D0 failed after a failed suspend: reported only");
    CHECK_EQ(RdcuEhciWakeGate(1, 0, 0, RDCU_EHCI_F_NORESUME), RDCU_EHCI_WAKE_NONE, "after USB_ERR_BUSY: nothing, nothing reported");
    CHECK_EQ(RdcuEhciWakeGate(1, 0, 0, 0), RDCU_EHCI_WAKE_NONE, "never suspended: nothing");
    CHECK_EQ(RdcuEhciWakeGate(1, 0, 1, 0), RDCU_EHCI_WAKE_START, "stopped for the sleep, S0 below: the header, the start");
    CHECK_EQ(RdcuEhciWakeGate(0, 0, 1, 0), RDCU_EHCI_WAKE_REPORT, "stopped for the sleep, S0 failed below: reported");
    CHECK_EQ(RdcuEhciWakeGate(0, 1, 0, 0), RDCU_EHCI_WAKE_GONE, "S0 failed or no D0, suspended: stopped as gone");
}

/* The configuration header at D0 (question 293). */
static void test_header(void)
{
    RDCU_EHCI_U32 b, c;

    CHECK_EQ(RdcuEhciHeaderCheck(0xFEBF1000UL, 0x0106UL, 0xFEBF1000UL, 0x0106UL, &b, &c), RDCU_EHCI_HDR_SAME, "as at the start: nothing written");
    CHECK_EQ(RdcuEhciHeaderCheck(0xFEBF1000UL, 0x0106UL, 0xFEBF1000UL, 0x0102UL, &b, &c), RDCU_EHCI_HDR_SAME, "bus mastering off is not the host's: nothing written");
    CHECK_EQ(RdcuEhciHeaderCheck(0xFEBF1000UL, 0x0106UL, 0x00000000UL, 0x0106UL, &b, &c), RDCU_EHCI_HDR_WRITE, "BAR0 0: written back");
    CHECK(b == 0xFEBF1000UL && c == 0x0106UL, "the start's BAR0, the command as it reads");
    CHECK_EQ(RdcuEhciHeaderCheck(0xFEBF1000UL, 0x0106UL, 0xFEBF1000UL, 0x0000UL, &b, &c), RDCU_EHCI_HDR_WRITE, "Memory Space Enable cleared: written back");
    CHECK(b == 0xFEBF1000UL && c == RDCU_EHCI_CMD_MSE, "Memory Space Enable set, bus mastering left off for the core");
    CHECK_EQ(RdcuEhciHeaderCheck(0xFEBF1000UL, 0x0106UL, 0x00000000UL, 0x0000UL, &b, &c), RDCU_EHCI_HDR_WRITE, "both lost: written back");
    CHECK(b == 0xFEBF1000UL && c == RDCU_EHCI_CMD_MSE, "both written");
    CHECK_EQ(RdcuEhciHeaderCheck(0xFEBF1000UL, 0x0106UL, b, c, &b, &c), RDCU_EHCI_HDR_SAME, "read as at the start after the write");
    CHECK_EQ(RdcuEhciHeaderCheck(0xFEBF1000UL, 0x0106UL, 0xFFFFFFFFUL, 0xFFFFUL, &b, &c), RDCU_EHCI_HDR_WRITE, "all ones: still different, gone");
    CHECK_EQ(RdcuEhciHeaderCheck(0xFEBF1000UL, 0x0106UL, 0xFEBF1000UL, 0x10106UL, &b, &c), RDCU_EHCI_HDR_SAME, "the status half of the dword is not compared");
    CHECK_EQ(RdcuEhciHeaderCheck(0xFEBF1000UL, 0x0106UL, 0x00000000UL, 0x00100104UL, &b, &c), RDCU_EHCI_HDR_WRITE, "BAR0 lost, status bits set above the command");
    CHECK_EQ(c, 0x0106UL, "the command written is 16 bits, the status half not carried into it");
}

/* The restart after the stop and disconnect, with each failure (section
   5.4.4, step 6; question 294). Results[] are the answers of the stages
   met in order; Want[] the stages met, ending in RS_DONE. */
static int RestartWalk(const int *Results, RDCU_EHCI_U32 *Flags, int *Met)
{
    int st = RDCU_EHCI_RS_RELEASE;
    int n = 0;

    *Flags = 0;
    while (st != RDCU_EHCI_RS_DONE && n < 8) {
        int res = Results[n];
        Met[n++] = st;
        st = RdcuEhciRestartStep(st, res, Flags);
    }
    Met[n] = st;
    return n;
}

static void test_restart_step(void)
{
    static const int whole[] = { RDCU_EHCI_R_OK, RDCU_EHCI_R_OK };
    static const int relkept[] = { RDCU_EHCI_R_DMAKEPT };
    static const int relother[] = { RDCU_EHCI_R_BUSY };
    static const int startfail[] = { RDCU_EHCI_R_OK, RDCU_EHCI_R_IO };
    RDCU_EHCI_U32 f;
    int met[10];
    int n;

    n = RestartWalk(whole, &f, met);
    CHECK(n == 2 && met[0] == RDCU_EHCI_RS_RELEASE && met[1] == RDCU_EHCI_RS_START &&
          met[2] == RDCU_EHCI_RS_DONE, "restart releases, then starts with its internal connection");
    CHECK_EQ(f, 0, "whole: nothing reported, nothing kept");
    n = RestartWalk(relkept, &f, met);
    CHECK(n == 1 && met[0] == RDCU_EHCI_RS_RELEASE && met[1] == RDCU_EHCI_RS_DONE, "release kept: no start");
    CHECK_EQ(f, RDCU_EHCI_F_KEEP | RDCU_EHCI_F_REPORT, "release kept: memory kept, reported");
    n = RestartWalk(relother, &f, met);
    CHECK(n == 1 && met[1] == RDCU_EHCI_RS_DONE, "release another error: no start");
    CHECK_EQ(f, RDCU_EHCI_F_KEEP | RDCU_EHCI_F_REPORT | RDCU_EHCI_F_LOG, "release another error: logged, kept, reported");
    n = RestartWalk(startfail, &f, met);
    CHECK(n == 2 && met[1] == RDCU_EHCI_RS_START && met[2] == RDCU_EHCI_RS_DONE, "start failed: no interrupt connected");
    CHECK_EQ(f, RDCU_EHCI_F_REPORT, "start failed: reported, memory by the core's mark");
    f = 0;
    CHECK_EQ(RdcuEhciRestartStep(RDCU_EHCI_RS_START, RDCU_EHCI_R_OK, &f), RDCU_EHCI_RS_DONE,
             "successful restart has no further connection step");
    CHECK_EQ(f, 0, "successful restart sets no controller failure flags");
    CHECK_EQ(RdcuEhciRestartStep(RDCU_EHCI_RS_DONE, 0, &f), RDCU_EHCI_RS_DONE, "done stays done");
}

/* The power management capability (section 5.4.10). */
static void test_pmcap(void)
{
    RDCU_EHCI_U8 h[256];
    int i;

    for (i = 0; i < 256; i++) {
        h[i] = 0;
    }
    CHECK_EQ(RdcuEhciPmCap(h, 256), 0, "no capabilities list");
    h[0x06] = 0x10;
    h[0x34] = 0x50;
    h[0x50] = 0x0A;     /* the debug port (EHCI 1.0, appendix C) */
    h[0x51] = 0x58;
    h[0x58] = 0x01;
    h[0x59] = 0x00;
    CHECK_EQ(RdcuEhciPmCap(h, 256), 0x58, "the list walked to the power management capability");
    CHECK_EQ(RdcuEhciPmCap(h, 0x5C), 0, "a capability whose PMCSR is not read is not taken");
    CHECK_EQ(RdcuEhciPmCap(h, 0x3F), 0, "a header shorter than 40h: none");
    h[0x58] = 0x05;
    h[0x59] = 0x50;
    CHECK_EQ(RdcuEhciPmCap(h, 256), 0, "a list that loops ends");
    h[0x51] = 0x00;
    CHECK_EQ(RdcuEhciPmCap(h, 256), 0, "a list that ends without one: none");
    h[0x34] = 0x13;
    CHECK_EQ(RdcuEhciPmCap(h, 256), 0, "a pointer into the header proper: none");
}

/* The settings answered the core (RdcuEhciSettingAnswer): each row of
   rdcu_ehci_pure.h's list, RdcUsbHubMultiTt among them (rdc-usb-core
   record 0046, section 13.4), passed through as read where it was read and
   the core's default where it was not; any other name the default. */
#define TEST_SETTING_NARROW(s) s,

static const char *const TestSettingNames[] = {
    RDCU_EHCI_SETTING_NAMES(TEST_SETTING_NARROW)
};

static int test_setting_row(const char *Name)
{
    int i;

    for (i = 0; i < (int)(sizeof(TestSettingNames) / sizeof(TestSettingNames[0])); i++) {
        if (strcmp(TestSettingNames[i], Name) == 0) {
            return i;
        }
    }
    return -1;
}

static void test_interrupts(void)
{
    static const struct {
        RDCU_EHCI_U32 Type, Default;
    } defaults[] = {
        { RDCU_EHCI_HC_EHCI, RDCU_IRQ_LINE },
        { RDCU_EHCI_HC_UHCI, RDCU_IRQ_LINE },
        { RDCU_EHCI_HC_OHCI, RDCU_IRQ_LINE }
    };
    unsigned int i;
    int latched, shared;

    CHECK_EQ(test_setting_row("RdcUsbInterruptMode"), RDCU_EHCI_ROW_INTERRUPT_MODE,
             "the host reads the interrupt override from its registry row");
    for (i = 0; i < sizeof(defaults) / sizeof(defaults[0]); i++) {
        CHECK_EQ(RdcuEhciIrqDefault(0, 0, defaults[i].Type),
                 defaults[i].Default, "absent override takes the controller default");
        CHECK_EQ(RdcuEhciIrqDefault(0, 1, defaults[i].Type),
                 defaults[i].Default, "absent override ignores a stale value");
        CHECK_EQ(RdcuEhciIrqDefault(1, 0, defaults[i].Type),
                 defaults[i].Default, "an installed 0 takes the controller default");
        CHECK_EQ(RdcuEhciIrqDefault(1, 1, defaults[i].Type),
                 RDCU_IRQ_LINE, "an explicit one selects the line");
        CHECK_EQ(RdcuEhciIrqDefault(1, 2, defaults[i].Type),
                 RDCU_IRQ_NONE, "an explicit 2 selects polling");
        CHECK_EQ(RdcuEhciIrqDefault(1, 3, defaults[i].Type),
                 defaults[i].Default, "message-signalled mode takes the controller default");
        CHECK_EQ(RdcuEhciIrqDefault(1, 4, defaults[i].Type),
                 defaults[i].Default, "the xHCI test mode takes the controller default");
        CHECK_EQ(RdcuEhciIrqDefault(1, 0xFFFFFFFFUL, defaults[i].Type),
                 defaults[i].Default, "the largest number also takes the default");
    }

    CHECK_EQ(RdcuEhciIrqMode(RDCU_IRQ_LINE, 1, 0), RDCU_IRQ_LINE, "enabled with a translated line");
    CHECK_EQ(RdcuEhciIrqMode(RDCU_IRQ_NONE, 1, 0), RDCU_IRQ_NONE, "disabled with a line");
    CHECK_EQ(RdcuEhciIrqMode(RDCU_IRQ_LINE, 0, 0), RDCU_IRQ_NONE, "no translated grant");
    CHECK_EQ(RdcuEhciIrqMode(RDCU_IRQ_LINE, 1, 1), RDCU_IRQ_NONE, "message grant is not a line");
    RdcuEhciIrqParameters(0, 3, &latched, &shared);
    CHECK(!latched && shared, "level-sensitive shared line");
    RdcuEhciIrqParameters(1 | 4, 2, &latched, &shared);
    CHECK(latched && !shared, "latched private line with another flag set");
    RdcuEhciIrqParameters(4, 1, &latched, &shared);
    CHECK(!latched && !shared, "unrelated flags and disposition do not change mode or share");

    CHECK_EQ(RdcuEhciIrqStartMode(0), RDCU_IRQ_NONE, "failed connection starts in NONE");
    CHECK_EQ(RdcuEhciIrqStartMode(1), RDCU_IRQ_LINE, "connected line starts in LINE");
    CHECK(!RdcuEhciIrqArmAt(RDCU_STEP_BEFORE_RESET, 1), "gate closed at BEFORE_RESET");
    CHECK(RdcuEhciIrqArmAt(RDCU_STEP_BEFORE_ENABLE, 1), "gate opens at BEFORE_ENABLE");
    CHECK(!RdcuEhciIrqArmAt(RDCU_STEP_BEFORE_ENABLE, 0), "polled start leaves gate closed");
    CHECK(!RdcuEhciIrqArmAt(RDCU_STEP_HALTED, 1), "HALTED never arms the gate");
    CHECK(RdcuEhciIrqSyncNeeded(1), "synchronize on a connected object");
    CHECK(!RdcuEhciIrqSyncNeeded(0), "call directly without a connection");
    CHECK(RdcuEhciIrqDisconnectOwed(1, 1), "disconnect the moved line in the worker");
    CHECK(!RdcuEhciIrqDisconnectOwed(1, 0), "retain the line until the core moves delivery");
    CHECK(!RdcuEhciIrqDisconnectOwed(0, 1), "no disconnect owed without the object");
}

static void test_irq_watch_line(void)
{
    CHECK(RdcuEhciIrqLineActive(1, 0, 0, 0), "awake connected line is watched regardless of the ISR gate");
    CHECK(!RdcuEhciIrqLineActive(0, 0, 0, 0), "no watchdog without a connection");
    CHECK(!RdcuEhciIrqLineActive(1, 1, 0, 0), "core fallback stops sampling");
    CHECK(!RdcuEhciIrqLineActive(1, 0, 1, 0), "suspend stops sampling");
    CHECK(!RdcuEhciIrqLineActive(1, 0, 0, 1), "cancellation stops sampling");
}

static void test_irq_stale(void)
{
    RDCU_EHCI_IRQ_STALE look = { 0 };

    CHECK(!RdcuEhciIrqStale(&look, 4, 4, 1, 10, 0), "first look is the baseline");
    CHECK(!RdcuEhciIrqStale(&look, 4, 4, 1, 11, 1000), "second look is too early");
    CHECK(RdcuEhciIrqStale(&look, 4, 4, 1, 11, 2000),
          "one completion from the previous look makes the silent line stale at 2000 ms");
    CHECK(!RdcuEhciIrqStale(&look, 4, 5, 1, 13, 3000) && look.Looks == 0,
          "a claim ends the stale span");
    CHECK(!RdcuEhciIrqStale(&look, 5, 5, 1, 20, 3100), "new baseline after a claim");
    CHECK(!RdcuEhciIrqStale(&look, 5, 5, 1, 20, 4100), "second idle look");
    CHECK(!RdcuEhciIrqStale(&look, 5, 5, 1, 20, 5100), "stale span without completions is idle");
    CHECK(!RdcuEhciIrqStale(&look, 5, 5, 1, 21, 7100), "two looks with completions over 2000 ms are too few");
    CHECK(!RdcuEhciIrqStale(&look, 5, 5, 0, 0, 7200) && look.Looks == 0,
          "a missing snapshot ends the stale span");
    CHECK(!RdcuEhciIrqStale(&look, 5, 5, 1, 21, 8000), "baseline for a short span");
    CHECK(!RdcuEhciIrqStale(&look, 5, 5, 1, 22, 9000), "second look of a short span");
    CHECK(!RdcuEhciIrqStale(&look, 5, 5, 1, 23, 9999), "stale span of 1999 ms is too short");
    CHECK(!RdcuEhciIrqStale(&look, 5, 5, 0, 0, 10000) && look.Looks == 0,
          "a missing snapshot clears a span with completions");

    (void)RdcuEhciIrqStale(&look, 5, 5, 1, 25, 10100);
    (void)RdcuEhciIrqStale(&look, 5, 5, 1, 25, 11100);
    CHECK(!RdcuEhciIrqStale(&look, 5, 5, 1, 26, 12100),
          "a completion counted only at the evaluation look does not fire");
    CHECK(RdcuEhciIrqStale(&look, 5, 5, 1, 26, 12200),
          "the same completion fires one look later if the claims stay unchanged");

    CHECK(!RdcuEhciIrqStale(&look, 0xFFFFFFFFUL, 0, 1, 30, 12300) && look.Looks == 0,
          "a wrapped claim counter still breaks silence");
    CHECK(!RdcuEhciIrqStale(&look, 0, 0, 1, 0xFFFFFFFFUL, 0xFFFFFFFFUL - 999),
          "baseline before the clock and completion count wrap");
    CHECK(!RdcuEhciIrqStale(&look, 0, 0, 1, 0, 0), "second look after both wraps");
    CHECK(RdcuEhciIrqStale(&look, 0, 0, 1, 0, 1000),
          "a silent line is stale across clock and completion count wraps");

    look.Looks = 0;
    CHECK(!RdcuEhciIrqStale(&look, 0, 0, 1, 20, 0), "baseline precedes the first transfer");
    CHECK(!RdcuEhciIrqStale(&look, 0, 0, 1, 25, 100), "burst before the first periodic look");
    CHECK(!RdcuEhciIrqStale(&look, 0, 0, 1, 25, 1999), "no silent observation before two seconds");
    CHECK(RdcuEhciIrqStale(&look, 0, 0, 1, 25, 2000), "early burst is still evidence at two seconds");
    CHECK(!RdcuEhciIrqStale(&look, 0, 1, 1, 25, 2100), "a claim clears the silent observation");

    CHECK(!RdcuEhciIrqStale(&look, 0, 0, 1, 30, 0), "baseline for an idle connection");
    CHECK(!RdcuEhciIrqStale(&look, 0, 0, 1, 30, 100), "second idle sample");
    CHECK(!RdcuEhciIrqStale(&look, 0, 0, 1, 30, 2000), "a silent idle controller keeps its line");
    CHECK(!RdcuEhciIrqStale(&look, 0, 0, 1, 31, 2100), "a late first completion gets another look");
    CHECK(RdcuEhciIrqStale(&look, 0, 0, 1, 31, 2200), "zero claims retain the baseline through idle");
}

static void test_settings(void)
{
    RDCU_EHCI_U32 values[RDCU_EHCI_SETTING_COUNT];
    RDCU_EHCI_U8 present[RDCU_EHCI_SETTING_COUNT];
    int mtt = test_setting_row("RdcUsbHubMultiTt");
    int hubs = test_setting_row("RdcUsbUsb3Hubs");
    int i;

    CHECK_EQ((long)(sizeof(TestSettingNames) / sizeof(TestSettingNames[0])), RDCU_EHCI_SETTING_COUNT,
             "the count is the list's");
    CHECK_EQ(mtt >= 0, 1, "RdcUsbHubMultiTt is in the list");
    CHECK_EQ(test_setting_row("RdcUsbLogVerbosity"), RDCU_EHCI_ROW_LOG, "RdcUsbLogVerbosity is the level's row");
    CHECK_EQ(test_setting_row("RdcUsbDebugLevel"), -1, "RdcUsbDebugLevel is read no longer");
    CHECK_EQ(test_setting_row("RdcUsbVendorConfig") >= 0, 1, "RdcUsbVendorConfig is in the list");
    CHECK_EQ(test_setting_row("RdcUsbDisableControllers") >= 0, 1, "RdcUsbDisableControllers is in the list");
    CHECK_EQ(hubs >= 0, 1, "RdcUsbUsb3Hubs is in the list");
    CHECK_EQ(test_setting_row("RdcUsbAmdSmbusRev"), -1, "RdcUsbAmdSmbusRev is answered from the machine, not listed");
    CHECK_EQ(test_setting_row("RdcUsbMaxPciBus"), -1, "RdcUsbMaxPciBus is left to the core's default");
    if (mtt < 0 || hubs < 0) {
        return;
    }

    for (i = 0; i < RDCU_EHCI_SETTING_COUNT; i++) {
        values[i] = 0xA5A5A5A5UL;
        present[i] = 0;
    }
    /* nothing read: the core's default, as usbhub.c asks it (0) */
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbHubMultiTt", 0, values, present), 0UL,
             "RdcUsbHubMultiTt not read: the core's default 0");
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbHubMultiTt", 7, values, present), 7UL,
             "not read: whatever default the core asks with");

    present[mtt] = 1;
    values[mtt] = 1;
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbHubMultiTt", 0, values, present), 1UL,
             "RdcUsbHubMultiTt 1 read: 1 passed to the core");
    values[mtt] = 0;
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbHubMultiTt", 5, values, present), 0UL,
             "RdcUsbHubMultiTt 0 read: 0, not the default");
    values[mtt] = 2;
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbHubMultiTt", 0, values, present), 2UL,
             "RdcUsbHubMultiTt 2 read: passed as read, the core takes it as 0");
    values[mtt] = 0xFFFFFFFFUL;
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbHubMultiTt", 0, values, present), 0xFFFFFFFFUL,
             "every bit of the DWORD passed");
    values[mtt] = 1;

    /* one row read leaves the others at their defaults */
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbUsb3Hubs", 1, values, present), 1UL,
             "RdcUsbUsb3Hubs not read beside RdcUsbHubMultiTt: its default");
    present[hubs] = 1;
    values[hubs] = 0;
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbUsb3Hubs", 1, values, present), 0UL,
             "RdcUsbUsb3Hubs read: its own value");
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbHubMultiTt", 0, values, present), 1UL,
             "RdcUsbHubMultiTt keeps its own value");
    present[mtt] = 0;
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbHubMultiTt", 0, values, present), 0UL,
             "read again and absent: the default, not the earlier value");

    /* the level: RdcUsbDebugLevel, the core's name, answered by the scale
       from RdcUsbLogVerbosity's row (design record 0064, section 9.3) */
    present[RDCU_EHCI_ROW_LOG] = 0;
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbDebugLevel", 2, values, present), 3UL,
             "the level absent: UsbDebugLevel 3 whatever the core's default");
    present[RDCU_EHCI_ROW_LOG] = 1;
    values[RDCU_EHCI_ROW_LOG] = 0;
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbDebugLevel", 2, values, present), 0UL, "level 0: 0");
    values[RDCU_EHCI_ROW_LOG] = 1;
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbDebugLevel", 2, values, present), 3UL, "level 1: 3");
    values[RDCU_EHCI_ROW_LOG] = 2;
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbDebugLevel", 2, values, present), 4UL, "level 2: 4");
    values[RDCU_EHCI_ROW_LOG] = 7;
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbDebugLevel", 2, values, present), 4UL, "7 read as 2: 4");
    CHECK_EQ(RdcuEhciDebugLevel(1, 0), 3UL, "absent, whatever the value: the default level's");

    /* names not in the list, close ones included */
    for (i = 0; i < RDCU_EHCI_SETTING_COUNT; i++) {
        present[i] = 1;
        values[i] = 9;
    }
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbHubMultiT", 3, values, present), 3UL, "a prefix of the name");
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbHubMultiTtX", 3, values, present), 3UL, "the name and more");
    CHECK_EQ(RdcuEhciSettingAnswer("rdcusbhubmultitt", 3, values, present), 3UL, "the name in another case");
    CHECK_EQ(RdcuEhciSettingAnswer("", 3, values, present), 3UL, "an empty name");
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbMaxPciBus", 3, values, present), 3UL, "a name the host does not read");
    for (i = 0; i < RDCU_EHCI_SETTING_COUNT; i++) {
        CHECK_EQ(RdcuEhciSettingAnswer(TestSettingNames[i], 3, values, present), 9UL, TestSettingNames[i]);
    }
}

/* The service-pack check's log (RdcuEhciSystemOwnLog; record 0015, section
   6.4, question 1778): the installer's RdcUsbEhciSystemOwn value logged
   once, only where it is a read DWORD of 1. */
static void test_system_own(void)
{
    CHECK_EQ(RdcuEhciSystemOwnLog(1, 1, 0), 1, "read 1: logged");
    CHECK_EQ(RdcuEhciSystemOwnLog(0, 1, 0), 0, "read 0: not logged");
    CHECK_EQ(RdcuEhciSystemOwnLog(2, 1, 0), 0, "another value: not logged");
    CHECK_EQ(RdcuEhciSystemOwnLog(1, 0, 0), 0, "absent: not logged");
    CHECK_EQ(RdcuEhciSystemOwnLog(1, 1, 1), 0, "already logged: not again");
    CHECK_EQ(RdcuEhciSystemOwnLog(1, 0, 1), 0, "absent and already logged");
}

/* Design record 0052, step 1: the register window of a UHCI, an OHCI and
   an EHCI, as rdc-usb-core's discovery reads it (usbdisc.c,
   AddControllerAt). */
static void test_hc_window(void)
{
    RDCU_EHCI_U32 st;

    CHECK_EQ(RdcuHcWindow(0x0C030001UL, 0, 0x0000C041UL, &st), RDCU_WINDOW_IO, "a UHCI: its I/O window at 20h");
    CHECK_EQ(st, 0xC040UL, "masked to FFE0h");
    CHECK_EQ(RdcuHcWindow(0x0C030001UL, 0, 0x0000C05DUL, &st), RDCU_WINDOW_IO, "a UHCI whose BAR has bits 4:2 set");
    CHECK_EQ(st, 0xC040UL, "those bits masked off too");
    CHECK_EQ(RdcuHcWindow(0x0C030001UL, 0, 0x0000C040UL, &st), RDCU_WINDOW_NONE, "a UHCI whose BAR at 20h is memory");
    CHECK_EQ(st, 0, "no start");
    CHECK_EQ(RdcuHcWindow(0x0C030001UL, 0, 0x00000001UL, &st), RDCU_WINDOW_NONE, "a UHCI whose I/O BAR is unassigned");
    CHECK_EQ(RdcuHcWindow(0x0C030001UL, 0, 0x0000001DUL, &st), RDCU_WINDOW_NONE, "a UHCI whose I/O BAR masks to 0");
    CHECK_EQ(RdcuHcWindow(0x0C030001UL, 0xFEBF1000UL, 0, &st), RDCU_WINDOW_NONE, "a UHCI's BAR at 10h is not its window");
    CHECK_EQ(RdcuHcWindow(0x0C031001UL, 0xFEBF1008UL, 0, &st), RDCU_WINDOW_MEMORY, "an OHCI: its memory window at 10h");
    CHECK_EQ(st, 0xFEBF1000UL, "the low nibble masked");
    CHECK_EQ(RdcuHcWindow(0x0C031001UL, 0x0000E001UL, 0, &st), RDCU_WINDOW_NONE, "an OHCI whose BAR at 10h is I/O");
    CHECK_EQ(RdcuHcWindow(0x0C031001UL, 0, 0x0000C041UL, &st), RDCU_WINDOW_NONE, "an OHCI's BAR at 20h is not its window");
    CHECK_EQ(RdcuHcWindow(0x0C032001UL, 0xFEBF2000UL, 0, &st), RDCU_WINDOW_MEMORY, "an EHCI, as now");
    CHECK_EQ(RdcuHcWindow(0x0C033001UL, 0xFEBF2000UL, 0, &st), RDCU_WINDOW_NONE, "an xHCI is none of the three");
    CHECK_EQ(RdcuHcWindow(0x0C038001UL, 0xFEBF2000UL, 0, &st), RDCU_WINDOW_NONE, "another interface of class 0C03h");
    CHECK_EQ(RdcuHcWindow(0x01060101UL, 0xFEBF2000UL, 0x0000C041UL, &st), RDCU_WINDOW_NONE, "a function of another class");
    CHECK_EQ(RdcuHcWindow(0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, &st), RDCU_WINDOW_NONE, "a function not there");
}

/* Design record 0052, section 5.1: the gate by window and kind. */
static void test_hc_owned(void)
{
    static const RDCU_EHCI_U32 owned[4] = { 0xFEBF1000UL, 0x0000C040UL, 0, 0xFEBF2000UL };
    static const RDCU_EHCI_U8 kinds[4] = { RDCU_WINDOW_MEMORY, RDCU_WINDOW_IO, RDCU_WINDOW_NONE, RDCU_WINDOW_MEMORY };
    static const RDCU_EHCI_U8 mem[4] = { RDCU_WINDOW_MEMORY, RDCU_WINDOW_MEMORY, RDCU_WINDOW_MEMORY, RDCU_WINDOW_MEMORY };
    static const RDCU_EHCI_U32 grid[8] = { 0, 0x0000C041UL, 0x0000E001UL, 0xFEBF1000UL, 0xFEBF1008UL, 0xFEBF2000UL, 0xFEBF3000UL, 0xFFFFFFFFUL };
    static const RDCU_EHCI_U32 cls[5] = { 0x0C030010UL, 0x0C031010UL, 0x0C032010UL, 0x0C033010UL, 0xFFFFFFFFUL };
    static const RDCU_EHCI_U32 same[2] = { 0x0000C040UL, 0x0000C040UL };
    static const RDCU_EHCI_U8 samek[2] = { RDCU_WINDOW_MEMORY, RDCU_WINDOW_IO };
    RDCU_EHCI_U32 c, b, n;
    int agree = 1;

    CHECK_EQ(RdcuEhciHcIsOwned(0x0C030010UL, 0, 0x0000C041UL, owned, kinds, 4), 1, "a started UHCI by its port window");
    CHECK_EQ(RdcuEhciHcIsOwned(0x0C030010UL, 0, 0x0000C061UL, owned, kinds, 4), 0, "a UHCI not started");
    CHECK_EQ(RdcuEhciHcIsOwned(0x0C031010UL, 0xFEBF1000UL, 0, owned, kinds, 4), 1, "a started OHCI by its memory window");
    CHECK_EQ(RdcuEhciHcIsOwned(0x0C032010UL, 0xFEBF2000UL, 0, owned, kinds, 4), 1, "a started EHCI");
    CHECK_EQ(RdcuEhciHcIsOwned(0x0C033010UL, 0xFEBF2000UL, 0, owned, kinds, 4), 0, "an xHCI at a started window");
    CHECK_EQ(RdcuEhciHcIsOwned(0x0C031010UL, 0x0000C040UL, 0, owned, kinds, 4), 0, "a memory window at a port row's number");
    CHECK_EQ(RdcuEhciHcIsOwned(0x0C030010UL, 0, 0x0000C041UL, same, samek, 1), 0, "a port window at a memory row's number");
    CHECK_EQ(RdcuEhciHcIsOwned(0x0C030010UL, 0, 0x0000C041UL, same, samek, 2), 1, "the port row of the same number");
    CHECK_EQ(RdcuEhciHcIsOwned(0x0C031010UL, 0x0000C040UL, 0, same, samek, 2), 1, "the memory row of the same number");
    CHECK_EQ(RdcuEhciHcIsOwned(0x0C030010UL, 0, 0x0000C041UL, owned, kinds, 0), 0, "nothing started");
    CHECK_EQ(RdcuEhciHcIsOwned(0x0C031010UL, 0, 0, owned, kinds, 4), 0, "an unassigned BAR matches the free row");
    /* an EHCI's answer is RdcuEhciIsOwned's over every BAR of the grid,
       every row memory */
    for (c = 0; c < 5; c++) {
        for (b = 0; b < 8; b++) {
            for (n = 0; n <= 4; n++) {
                if ((cls[c] >> 8) == RDCU_EHCI_CLASS &&
                    RdcuEhciHcIsOwned(cls[c], grid[b], grid[(b + 1) % 8], owned, mem, n) !=
                    RdcuEhciIsOwned(cls[c], grid[b], owned, n)) {
                    agree = 0;
                }
            }
        }
    }
    CHECK_EQ(agree, 1, "an EHCI's answer equals RdcuEhciIsOwned's");
}

/* Design record 0052, section 5.2: the ports OsIn* and OsOut* may reach. */
static void test_packed_port_window(void)
{
    RDCU_EHCI_U32 row = RdcuEhciPackPortWindow(0xC040UL, 32);

    CHECK_EQ(row, 0xC0400020UL, "UHCI window packs its base and 32-byte length");
    CHECK(RdcuEhciPackedPortContains(row, 0xC042UL, 2), "USBSTS is inside the packed window");
    CHECK(RdcuEhciPackedPortContains(row, 0xC05CUL, 4), "last dword fits");
    CHECK(!RdcuEhciPackedPortContains(row, 0xC060UL, 1), "after the packed window");
    CHECK(!RdcuEhciPackedPortContains(row, 0xC03FUL, 1), "before the packed window");
    CHECK(!RdcuEhciPackedPortContains(row, 0xC05FUL, 2), "access straddles the packed window");
    CHECK(!RdcuEhciPackedPortContains(row, 0xC042UL, 0), "zero-byte access refused");
    CHECK(!RdcuEhciPackedPortContains(0, 0, 1), "cleared row is unreachable");
    CHECK_EQ(RdcuEhciPackPortWindow(0x10000UL, 32), 0, "base too wide to publish");
    CHECK_EQ(RdcuEhciPackPortWindow(0xC040UL, 0x10000UL), 0, "length too wide to publish");
    CHECK_EQ(RdcuEhciPackPortWindow(0xFFF0UL, 32), 0, "range exceeds the port address space");
}

static void test_port_window(void)
{
    static const RDCU_EHCI_U32 st[4] = { 0x0000C040UL, 0xFEBF1000UL, 0x0000C080UL, 0x0000FFE0UL };
    static const RDCU_EHCI_U32 ln[4] = { 0x20UL, 0x1000UL, 0x20UL, 0x20UL };
    static const RDCU_EHCI_U8 kd[4] = { RDCU_WINDOW_IO, RDCU_WINDOW_MEMORY, RDCU_WINDOW_NONE, RDCU_WINDOW_IO };
    static const RDCU_EHCI_U32 st1[1] = { 0x0000C040UL };
    static const RDCU_EHCI_U32 ln1[1] = { 1UL };
    static const RDCU_EHCI_U8 kd1[1] = { RDCU_WINDOW_IO };
    static const RDCU_EHCI_U32 st0[1] = { 0 };
    static const RDCU_EHCI_U32 ln0[1] = { 0x20UL };

    CHECK_EQ(RdcuEhciPortInWindow(0xC040UL, 2, st, ln, kd, 4), 1, "USBCMD, the window's first word");
    CHECK_EQ(RdcuEhciPortInWindow(0xC05EUL, 2, st, ln, kd, 4), 1, "the window's last word");
    CHECK_EQ(RdcuEhciPortInWindow(0xC05FUL, 1, st, ln, kd, 4), 1, "the window's last byte");
    CHECK_EQ(RdcuEhciPortInWindow(0xC05FUL, 2, st, ln, kd, 4), 0, "a word across the window's end");
    CHECK_EQ(RdcuEhciPortInWindow(0xC05CUL, 4, st, ln, kd, 4), 1, "the window's last dword");
    CHECK_EQ(RdcuEhciPortInWindow(0xC05EUL, 4, st, ln, kd, 4), 0, "a dword across the window's end");
    CHECK_EQ(RdcuEhciPortInWindow(0xC060UL, 1, st, ln, kd, 4), 0, "the byte after the window");
    CHECK_EQ(RdcuEhciPortInWindow(0xC03FUL, 1, st, ln, kd, 4), 0, "the byte before the window");
    CHECK_EQ(RdcuEhciPortInWindow(0xC03FUL, 2, st, ln, kd, 4), 0, "a word starting before the window");
    CHECK_EQ(RdcuEhciPortInWindow(0xC048UL, 3, st, ln, kd, 4), 0, "a size of 3");
    CHECK_EQ(RdcuEhciPortInWindow(0xC048UL, 0, st, ln, kd, 4), 0, "a size of 0");
    CHECK_EQ(RdcuEhciPortInWindow(0xC080UL, 1, st, ln, kd, 4), 0, "a free row's port");
    CHECK_EQ(RdcuEhciPortInWindow(0xFEBF1000UL, 4, st, ln, kd, 4), 0, "a memory row is no port window");
    CHECK_EQ(RdcuEhciPortInWindow(0xFFFCUL, 4, st, ln, kd, 4), 1, "the last dword below 10000h");
    CHECK_EQ(RdcuEhciPortInWindow(0xFFFEUL, 4, st, ln, kd, 4), 0, "a dword past the top row's end");
    CHECK_EQ(RdcuEhciPortInWindow(0xFFFFFFFEUL, 4, st, ln, kd, 4), 0, "a port near the top of 32 bits");
    CHECK_EQ(RdcuEhciPortInWindow(0xC040UL, 2, st, ln, kd, 0), 0, "no row");
    CHECK_EQ(RdcuEhciPortInWindow(0xC040UL, 1, st1, ln1, kd1, 1), 1, "a one-byte row, its byte");
    CHECK_EQ(RdcuEhciPortInWindow(0xC040UL, 2, st1, ln1, kd1, 1), 0, "a one-byte row is shorter than a word");
    CHECK_EQ(RdcuEhciPortInWindow(0x0000UL, 1, st0, ln0, kd1, 1), 0, "a row at port 0 matches nothing");
}

static void res(RDCU_EHCI_RES *R, RDCU_EHCI_U8 Kind, RDCU_EHCI_U32 Low, RDCU_EHCI_U32 High,
                RDCU_EHCI_U32 Length)
{
    R->Kind = Kind;
    R->Low = Low;
    R->High = High;
    R->Length = Length;
}

/* Design record 0052, section 5.3: the start's window. */
static void test_pick_window(void)
{
    RDCU_EHCI_RES raw[3];
    RDCU_EHCI_RES tr[3];
    RDCU_EHCI_U32 ix, kd;

    /* an EHCI or OHCI: the interrupt first, then its memory */
    res(&raw[0], RDCU_WINDOW_NONE, 11, 0, 0);
    res(&tr[0], RDCU_WINDOW_NONE, 0x3B, 0, 0);
    res(&raw[1], RDCU_WINDOW_MEMORY, 0xFEBF1000UL, 0, 0x1000UL);
    res(&tr[1], RDCU_WINDOW_MEMORY, 0xFEBF1000UL, 0, 0x1000UL);
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 2, 0, &ix, &kd), RDCU_EHCI_PICK_OK, "a memory window");
    CHECK_EQ(ix, 1, "its index");
    CHECK_EQ(kd, RDCU_WINDOW_MEMORY, "its kind");
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 2, 1, &ix, &kd), RDCU_EHCI_PICK_OK, "low translated memory on VMM");
    tr[1].High = 2;
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 2, 1, &ix, &kd), RDCU_EHCI_PICK_HIGH, "high translated memory refused on VMM");
    CHECK_EQ(ix, 1, "refused translated window index");
    CHECK_EQ(kd, RDCU_WINDOW_MEMORY, "refused translated window kind");
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 2, 0, &ix, &kd), RDCU_EHCI_PICK_OK, "high translated memory accepted on NT");
    tr[1].High = 0;

    res(&raw[1], RDCU_WINDOW_MEMORY, 0xFEBF1000UL, 1, 0x1000UL);
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 2, 0, &ix, &kd), RDCU_EHCI_PICK_HIGH, "a memory window above 4 GB refused, as now");
    res(&raw[1], RDCU_WINDOW_MEMORY, 0, 0, 0x1000UL);
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 2, 0, &ix, &kd), RDCU_EHCI_PICK_HIGH, "a memory window at 0 refused, as now");
    res(&raw[1], RDCU_WINDOW_MEMORY, 0xFEBF1000UL, 0, 0x1000UL);
    res(&tr[1], RDCU_WINDOW_IO, 0xFEBF1000UL, 0, 0x1000UL);
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 2, 0, &ix, &kd), RDCU_EHCI_PICK_NONE, "raw memory translated otherwise is no window, as now");
    CHECK_EQ(kd, RDCU_WINDOW_NONE, "no kind");

    /* a UHCI: its port window */
    res(&raw[1], RDCU_WINDOW_IO, 0xC040UL, 0, 0x20UL);
    res(&tr[1], RDCU_WINDOW_IO, 0xC040UL, 0, 0x20UL);
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 2, 0, &ix, &kd), RDCU_EHCI_PICK_OK, "a port window");
    CHECK_EQ(ix, 1, "its index");
    CHECK_EQ(kd, RDCU_WINDOW_IO, "its kind");
    res(&tr[1], RDCU_WINDOW_MEMORY, 0xC040UL, 0, 0x20UL);
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 2, 0, &ix, &kd), RDCU_EHCI_PICK_PORT_XLATE, "a port translated to memory refused");
    CHECK_EQ(kd, RDCU_WINDOW_IO, "the kind of the window refused");
    res(&tr[1], RDCU_WINDOW_IO, 0xD040UL, 0, 0x20UL);
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 2, 0, &ix, &kd), RDCU_EHCI_PICK_PORT_XLATE, "a port translated to another port refused");
    res(&tr[1], RDCU_WINDOW_IO, 0xC040UL, 1, 0x20UL);
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 2, 0, &ix, &kd), RDCU_EHCI_PICK_PORT_XLATE, "a translated port with a high dword refused");
    res(&tr[1], RDCU_WINDOW_IO, 0xFFF0UL, 0, 0x20UL);
    res(&raw[1], RDCU_WINDOW_IO, 0xFFF0UL, 0, 0x20UL);
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 2, 0, &ix, &kd), RDCU_EHCI_PICK_PORT_RANGE, "a port window past FFFFh refused");
    res(&tr[1], RDCU_WINDOW_IO, 0xFFE0UL, 0, 0x20UL);
    res(&raw[1], RDCU_WINDOW_IO, 0xFFE0UL, 0, 0x20UL);
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 2, 0, &ix, &kd), RDCU_EHCI_PICK_OK, "a port window ending at FFFFh");
    res(&tr[1], RDCU_WINDOW_IO, 0x10000UL, 0, 0x20UL);
    res(&raw[1], RDCU_WINDOW_IO, 0x10000UL, 0, 0x20UL);
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 2, 0, &ix, &kd), RDCU_EHCI_PICK_PORT_RANGE, "a port at 10000h refused");
    res(&tr[1], RDCU_WINDOW_IO, 0, 0, 0x20UL);
    res(&raw[1], RDCU_WINDOW_IO, 0, 0, 0x20UL);
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 2, 0, &ix, &kd), RDCU_EHCI_PICK_PORT_RANGE, "a port at 0 refused");
    res(&tr[1], RDCU_WINDOW_IO, 0xC040UL, 0, 0);
    res(&raw[1], RDCU_WINDOW_IO, 0xC040UL, 0, 0);
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 2, 0, &ix, &kd), RDCU_EHCI_PICK_PORT_RANGE, "a port window of no length refused");

    /* memory before a port, whatever the order */
    res(&raw[1], RDCU_WINDOW_IO, 0xC040UL, 0, 0x20UL);
    res(&tr[1], RDCU_WINDOW_IO, 0xC040UL, 0, 0x20UL);
    res(&raw[2], RDCU_WINDOW_MEMORY, 0xFEBF1000UL, 0, 0x1000UL);
    res(&tr[2], RDCU_WINDOW_MEMORY, 0xFEBF1000UL, 0, 0x1000UL);
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 3, 0, &ix, &kd), RDCU_EHCI_PICK_OK, "a port and a memory window");
    CHECK_EQ(ix, 2, "the memory window taken, as the start takes it now");
    CHECK_EQ(kd, RDCU_WINDOW_MEMORY, "memory");
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 1, 0, &ix, &kd), RDCU_EHCI_PICK_NONE, "the interrupt alone");
    CHECK_EQ(RdcuEhciPickWindow(raw, tr, 0, 0, &ix, &kd), RDCU_EHCI_PICK_NONE, "an empty list");
}

/* ------------------------------------------------------------------ */
/* The user-mode door (design record 0020)                             */
/* ------------------------------------------------------------------ */

static RDCU_EHCI_U32 DoorLe32(const RDCU_EHCI_U8 *B, RDCU_EHCI_U32 Off)
{
    return (RDCU_EHCI_U32)B[Off] | ((RDCU_EHCI_U32)B[Off + 1] << 8) |
           ((RDCU_EHCI_U32)B[Off + 2] << 16) | ((RDCU_EHCI_U32)B[Off + 3] << 24);
}

static RDCU_EHCI_U32 DoorLe16(const RDCU_EHCI_U8 *B, RDCU_EHCI_U32 Off)
{
    return (RDCU_EHCI_U32)B[Off] | ((RDCU_EHCI_U32)B[Off + 1] << 8);
}

static void DoorFill(RDCU_EHCI_U8 *B, RDCU_EHCI_U32 Len, RDCU_EHCI_U8 V)
{
    RDCU_EHCI_U32 i;

    for (i = 0; i < Len; i++) {
        B[i] = V;
    }
}

/* Every route of sections 4.1 to 4.3: the method bits refused first, on
   each door, for every code the door answers. */
/* Design record 0052, section 5.8: a function's type by its class code,
   and the type an FDO is taken for by its window before its function is
   found (question 1213). */
static void test_hc_type(void)
{
    CHECK_EQ(RdcuEhciHcType(0x0C030001UL), RDCU_EHCI_HC_UHCI, "a UHCI");
    CHECK_EQ(RdcuEhciHcType(0x0C031010UL), RDCU_EHCI_HC_OHCI, "an OHCI");
    CHECK_EQ(RdcuEhciHcType(0x0C032000UL), RDCU_EHCI_HC_EHCI, "an EHCI");
    CHECK_EQ(RdcuEhciHcType(0x0C033000UL), RDCU_EHCI_HC_NONE, "an xHCI is none of the three");
    CHECK_EQ(RdcuEhciHcType(0x0C038000UL), RDCU_EHCI_HC_NONE, "another interface");
    CHECK_EQ(RdcuEhciHcType(0x02000000UL), RDCU_EHCI_HC_NONE, "another class");
    CHECK_EQ(RdcuEhciHcType(0xFFFFFFFFUL), RDCU_EHCI_HC_NONE, "a function not there");
    CHECK_EQ(RdcuEhciWindowType(RDCU_WINDOW_IO), RDCU_EHCI_HC_UHCI, "a port window: a UHCI");
    CHECK_EQ(RdcuEhciWindowType(RDCU_WINDOW_MEMORY), RDCU_EHCI_HC_EHCI, "a memory window: an EHCI, as before");
    CHECK_EQ(RdcuEhciWindowType(RDCU_WINDOW_NONE), RDCU_EHCI_HC_NONE, "no window");
}

/* Design record 0052, section 5.1: each row's kind kept from its add to its
   sweep, and a port row and a memory row of the same number kept apart; the
   port I/O gate (RdcuEhciPortInWindow) on the rows read at each step. */
static void test_table_kinds(void)
{
    RDCU_EHCI_OWNED t;
    RDCU_EHCI_U32 r[RDCU_EHCI_OWNED_MAX];
    RDCU_EHCI_U32 ln[RDCU_EHCI_OWNED_MAX];
    RDCU_EHCI_U8 k[RDCU_EHCI_OWNED_MAX];
    RDCU_EHCI_U32 a, b, c, i;

    memset(&t, 0xA5, sizeof(t));
    for (i = 0; i < RDCU_EHCI_OWNED_MAX; i++) {
        t.State[i] = RDCU_EHCI_ROW_FREE;
        ln[i] = 0x20UL;
    }
    CHECK_EQ(RdcuEhciOwnedAddKind(&t, 0x0000C040UL, RDCU_WINDOW_NONE), 0, "a row of no kind refused");
    CHECK_EQ(RdcuEhciOwnedAddKind(&t, 0x0000C040UL, 3), 0, "a row of an unknown kind refused");
    CHECK_EQ(RdcuEhciOwnedAddKind(&t, 0, RDCU_WINDOW_IO), 0, "a port row at 0 refused");
    a = RdcuEhciOwnedAddKind(&t, 0x0000C040UL, RDCU_WINDOW_IO);
    b = RdcuEhciOwnedAddKind(&t, 0x0000C040UL, RDCU_WINDOW_MEMORY);
    c = RdcuEhciOwnedAdd(&t, 0xFEBF1000UL);
    CHECK_EQ(a, 1, "a UHCI's port row");
    CHECK_EQ(b, 2, "a memory row of the same number");
    CHECK_EQ(c, 3, "RdcuEhciOwnedAdd's row");
    RdcuEhciOwnedReachableKinds(&t, r, k);
    CHECK(r[0] == 0x0000C040UL && k[0] == RDCU_WINDOW_IO, "the port row, its kind");
    CHECK(r[1] == 0x0000C040UL && k[1] == RDCU_WINDOW_MEMORY, "the memory row, its kind");
    CHECK(r[2] == 0xFEBF1000UL && k[2] == RDCU_WINDOW_MEMORY, "RdcuEhciOwnedAdd's row is memory");
    CHECK(r[3] == 0 && k[3] == RDCU_WINDOW_NONE, "a free row: 0 and no kind, whatever its bytes held");
    CHECK_EQ(RdcuEhciHcIsOwned(0x0C030000UL, 0, 0x0000C041UL, r, k, RDCU_EHCI_OWNED_MAX), 1, "the UHCI reachable");
    RdcuEhciOwnedLeave(&t, a);
    RdcuEhciOwnedReachableKinds(&t, r, k);
    CHECK(r[0] == 0x0000C040UL && k[0] == RDCU_WINDOW_IO, "a leaving row keeps its kind");
    CHECK_EQ(RdcuEhciHcIsOwned(0x0C030000UL, 0, 0x0000C041UL, r, k, RDCU_EHCI_OWNED_MAX), 1, "a leaving UHCI stays reachable");
    CHECK_EQ(RdcuEhciPortInWindow(0xC040UL, 2, r, ln, k, RDCU_EHCI_OWNED_MAX), 1, "a leaving UHCI's ports still reached");
    RdcuEhciOwnedSweep(&t);
    RdcuEhciOwnedReachableKinds(&t, r, k);
    CHECK(r[0] == 0 && k[0] == RDCU_WINDOW_NONE, "swept: no address, no kind");
    CHECK_EQ(RdcuEhciPortInWindow(0xC040UL, 2, r, ln, k, RDCU_EHCI_OWNED_MAX), 0, "swept: its ports not reached, the memory row of that number not a port window");
    CHECK(t.Kind[0] == RDCU_WINDOW_NONE, "the sweep clears the row's kind");
    CHECK_EQ(RdcuEhciHcIsOwned(0x0C030000UL, 0, 0x0000C041UL, r, k, RDCU_EHCI_OWNED_MAX), 0, "the UHCI hidden after the sweep");
    CHECK_EQ(RdcuEhciHcIsOwned(0x0C031000UL, 0x0000C040UL, 0, r, k, RDCU_EHCI_OWNED_MAX), 1, "the memory row of that number untouched");
    CHECK(r[1] == 0x0000C040UL && k[1] == RDCU_WINDOW_MEMORY, "its kind untouched");
    CHECK_EQ(RdcuEhciOwnedAdd(&t, 0xFEBF3000UL), 1, "the swept row reused");
    RdcuEhciOwnedReachableKinds(&t, r, k);
    CHECK(r[0] == 0xFEBF3000UL && k[0] == RDCU_WINDOW_MEMORY, "reused as memory, not as the port it was");
    CHECK_EQ(RdcuEhciPortInWindow(0xC040UL, 2, r, ln, k, RDCU_EHCI_OWNED_MAX), 0, "reused as memory: the old ports still not reached");
    RdcuEhciOwnedReachable(&t, r);
    CHECK(r[0] == 0xFEBF3000UL && r[1] == 0x0000C040UL && r[2] == 0xFEBF1000UL, "RdcuEhciOwnedReachable as before");
}

/* A machine for the three-type lookup (RdcuEhciFindHc): as FD_FN, with the
   register at 20h. */
typedef struct _FH_FN {
    RDCU_EHCI_U32 Bus, Dev, Fn;
    RDCU_EHCI_U32 Id;
    RDCU_EHCI_U32 Class;
    RDCU_EHCI_U8  HdrType;
    RDCU_EHCI_U32 Bar0;
    RDCU_EHCI_U32 Bar4;
    RDCU_EHCI_U32 Len;          /* bytes it answers; 0 the whole read */
} FH_FN;

typedef struct _FH_MACHINE {
    const FH_FN   *Fns;
    int            Count;
    RDCU_EHCI_U32  Buses;
    RDCU_EHCI_U32  LastLen;     /* the length the walk read last */
} FH_MACHINE;

static RDCU_EHCI_U32 FhRead(void *Ctx, RDCU_EHCI_U32 Bus, RDCU_EHCI_U32 Dev,
                            RDCU_EHCI_U32 Fn, RDCU_EHCI_U8 *Buf, RDCU_EHCI_U32 Len)
{
    FH_MACHINE *m = (FH_MACHINE *)Ctx;
    RDCU_EHCI_U32 i;
    int k;

    m->LastLen = Len;
    if (Bus >= 32 || (m->Buses & (1UL << Bus)) == 0) {
        return 0;
    }
    for (i = 0; i < Len; i++) {
        Buf[i] = 0xFF;
    }
    for (k = 0; k < m->Count; k++) {
        const FH_FN *f = &m->Fns[k];

        if (f->Bus == Bus && f->Dev == Dev && f->Fn == Fn) {
            for (i = 0; i < Len; i++) {
                Buf[i] = 0;
            }
            FdPut32(Buf, f->Id);
            FdPut32(Buf + 8, f->Class);
            Buf[0x0E] = f->HdrType;
            if (Len >= 0x14) {
                FdPut32(Buf + 0x10, f->Bar0);
            }
            if (Len >= 0x24) {
                FdPut32(Buf + 0x20, f->Bar4);
            }
            return (f->Len != 0 && f->Len < Len) ? f->Len : Len;
        }
    }
    return 2;
}

static int FhRun(FH_MACHINE *M, const FH_FN *Fns, int Count, RDCU_EHCI_U32 Raw, RDCU_EHCI_U32 Kind,
                 RDCU_EHCI_U32 *Bus, RDCU_EHCI_U32 *Dev, RDCU_EHCI_U32 *Fn, RDCU_EHCI_U32 *Cls)
{
    M->Fns = Fns;
    M->Count = Count;
    M->Buses = 0x5UL;
    M->LastLen = 0;
    *Bus = *Dev = *Fn = *Cls = 0xEE;
    return RdcuEhciFindHc(FhRead, M, 255, Raw, Kind, Bus, Dev, Fn, Cls);
}

/* Design record 0052, section 5.8: the start's lookup of its function by
   its window's address and kind: the ICH9 set's UHCI companions at 00:1d.0
   to 2 and its EHCI at 00:1d.7, an OHCI at 00:06.0, an OHCI on bus 2 whose
   memory window has the number of the first UHCI's ports, and a UHCI whose
   header is read short of 20h. */
static void test_find_hc(void)
{
    static const FH_FN m[] = {
        { 0, 0x00, 0, 0x29C08086UL, 0x06000000UL, 0x00, 0x00000000UL, 0x00000000UL, 0 },
        { 0, 0x1D, 0, 0x29348086UL, 0x0C030000UL, 0x80, 0x00000000UL, 0x0000C001UL, 0 },
        { 0, 0x1D, 1, 0x29358086UL, 0x0C030000UL, 0x00, 0x00000000UL, 0x0000C021UL, 0 },
        { 0, 0x1D, 2, 0x29368086UL, 0x0C030000UL, 0x00, 0x00000000UL, 0x0000C041UL, 0 },
        { 0, 0x1D, 7, 0x293A8086UL, 0x0C032000UL, 0x00, 0xFEBF1000UL, 0x00000000UL, 0 },
        { 0, 0x06, 0, 0x003F106BUL, 0x0C031000UL, 0x00, 0xFEBF5000UL, 0x00000000UL, 0 },
        { 0, 0x07, 0, 0x71128086UL, 0x0C030000UL, 0x00, 0x00000000UL, 0x0000D001UL, 0x20 },
        { 2, 0x00, 0, 0x00351033UL, 0x0C031010UL, 0x00, 0x0000C000UL, 0x00000000UL, 0 }
    };
    FH_MACHINE h;
    RDCU_EHCI_U32 bus, dev, fn, cls;

    CHECK_EQ(FhRun(&h, m, 8, 0xC000UL, RDCU_WINDOW_IO, &bus, &dev, &fn, &cls), 1, "a UHCI found by its port window");
    CHECK(bus == 0 && dev == 0x1D && fn == 0, "at 00:1d.0");
    CHECK_EQ(RdcuEhciHcType(cls), RDCU_EHCI_HC_UHCI, "its class read: a UHCI");
    CHECK_EQ(h.LastLen >= RDCU_EHCI_FIND_HC_HDR_LEN, 1, "the header read past 20h");
    CHECK_EQ(FhRun(&h, m, 8, 0xC040UL, RDCU_WINDOW_IO, &bus, &dev, &fn, &cls), 1, "the third UHCI");
    CHECK(bus == 0 && dev == 0x1D && fn == 2, "at 00:1d.2");
    CHECK_EQ(FhRun(&h, m, 8, 0xFEBF1000UL, RDCU_WINDOW_MEMORY, &bus, &dev, &fn, &cls), 1, "the EHCI by its memory window");
    CHECK(bus == 0 && dev == 0x1D && fn == 7 && RdcuEhciHcType(cls) == RDCU_EHCI_HC_EHCI, "at 00:1d.7, an EHCI");
    CHECK_EQ(FhRun(&h, m, 8, 0xFEBF5000UL, RDCU_WINDOW_MEMORY, &bus, &dev, &fn, &cls), 1, "an OHCI by its memory window");
    CHECK(bus == 0 && dev == 0x06 && fn == 0 && RdcuEhciHcType(cls) == RDCU_EHCI_HC_OHCI, "at 00:06.0, an OHCI");
    CHECK_EQ(FhRun(&h, m, 8, 0xC000UL, RDCU_WINDOW_MEMORY, &bus, &dev, &fn, &cls), 1, "memory at the UHCI's number: the OHCI");
    CHECK(bus == 2 && dev == 0 && fn == 0 && RdcuEhciHcType(cls) == RDCU_EHCI_HC_OHCI, "at 02:00.0, not the UHCI");
    CHECK_EQ(FhRun(&h, m, 8, 0xFEBF1000UL, RDCU_WINDOW_IO, &bus, &dev, &fn, &cls), 0, "a memory window asked as a port");
    CHECK_EQ(FhRun(&h, m, 8, 0xD000UL, RDCU_WINDOW_IO, &bus, &dev, &fn, &cls), 0, "a UHCI read short of 20h does not match");
    CHECK_EQ(FhRun(&h, m, 8, 0xC020UL, RDCU_WINDOW_NONE, &bus, &dev, &fn, &cls), 0, "no kind");
    CHECK_EQ(FhRun(&h, m, 8, 0, RDCU_WINDOW_IO, &bus, &dev, &fn, &cls), 0, "an address of 0");
    CHECK_EQ(FhRun(&h, m, 8, 0xC060UL, RDCU_WINDOW_IO, &bus, &dev, &fn, &cls), 0, "no function at that port");
    CHECK(bus == 0xEE && dev == 0xEE && fn == 0xEE && cls == 0xEE, "nothing written when none matches");
    CHECK_EQ(RdcuEhciFindController(FhRead, &h, 255, 0xFEBF5000UL, &bus, &dev, &fn), 0, "the EHCI lookup passes over an OHCI, as before");
    CHECK_EQ(RdcuEhciFindController(FhRead, &h, 255, 0xFEBF1000UL, &bus, &dev, &fn), 1, "and finds the EHCI");
    h.Buses = 0;
    CHECK_EQ(RdcuEhciFindHc(FhRead, &h, 255, 0xC000UL, RDCU_WINDOW_IO, &bus, &dev, &fn, &cls), 0, "bus 0 not readable");
}

/* Design record 0052, section 5.8: the configuration header at D0 of a
   UHCI, by its register at 20h and I/O Space Enable. */
static void test_header_kind(void)
{
    RDCU_EHCI_U32 b, c, b2, c2;

    CHECK_EQ(RdcuEhciHeaderBar(RDCU_WINDOW_IO), 0x20, "a UHCI's window at 20h");
    CHECK_EQ(RdcuEhciHeaderBar(RDCU_WINDOW_MEMORY), 0x10, "a memory window at 10h");
    CHECK_EQ(RdcuEhciHeaderCheckKind(RDCU_WINDOW_IO, 0x0000C041UL, 0x0005UL, 0x0000C041UL, 0x0005UL, &b, &c), RDCU_EHCI_HDR_SAME, "a UHCI as at the start");
    CHECK_EQ(RdcuEhciHeaderCheckKind(RDCU_WINDOW_IO, 0x0000C041UL, 0x0005UL, 0x0000C041UL, 0x0001UL, &b, &c), RDCU_EHCI_HDR_SAME, "bus mastering off is not the host's");
    CHECK_EQ(RdcuEhciHeaderCheckKind(RDCU_WINDOW_IO, 0x0000C041UL, 0x0005UL, 0x0000C041UL, 0x0007UL, &b, &c), RDCU_EHCI_HDR_SAME, "Memory Space Enable is not a UHCI's to check");
    CHECK_EQ(RdcuEhciHeaderCheckKind(RDCU_WINDOW_IO, 0x0000C041UL, 0x0005UL, 0x00000001UL, 0x0005UL, &b, &c), RDCU_EHCI_HDR_WRITE, "the register at 20h changed: written back");
    CHECK(b == 0x0000C041UL && c == 0x0005UL, "the start's register at 20h, the command as it reads");
    CHECK_EQ(RdcuEhciHeaderCheckKind(RDCU_WINDOW_IO, 0x0000C041UL, 0x0005UL, 0x0000C041UL, 0x0004UL, &b, &c), RDCU_EHCI_HDR_WRITE, "I/O Space Enable cleared: written back");
    CHECK(b == 0x0000C041UL && c == 0x0005UL, "I/O Space Enable set, bus mastering as it reads");
    CHECK_EQ(RdcuEhciHeaderCheckKind(RDCU_WINDOW_IO, 0x0000C041UL, 0x0005UL, 0x0000C041UL, 0x0000UL, &b, &c), RDCU_EHCI_HDR_WRITE, "everything cleared");
    CHECK_EQ(c, RDCU_EHCI_CMD_IOSE, "I/O Space Enable alone set, nothing else");
    CHECK_EQ(RdcuEhciHeaderCheckKind(RDCU_WINDOW_IO, 0x0000C041UL, 0x0005UL, b, c, &b2, &c2), RDCU_EHCI_HDR_SAME, "read as at the start after the write");
    CHECK_EQ(RdcuEhciHeaderCheckKind(RDCU_WINDOW_IO, 0x0000C041UL, 0x0005UL, 0xFFFFFFFFUL, 0xFFFFUL, &b, &c), RDCU_EHCI_HDR_WRITE, "a restoration that does not hold: still different");
    CHECK_EQ(RdcuEhciHeaderCheckKind(RDCU_WINDOW_MEMORY, 0xFEBF1000UL, 0x0106UL, 0xFEBF1000UL, 0x0105UL, &b, &c), RDCU_EHCI_HDR_WRITE, "a memory window checks Memory Space Enable");
    CHECK_EQ(c, 0x0107UL, "Memory Space Enable set, I/O Space Enable left as it reads");
    CHECK_EQ(RdcuEhciHeaderCheckKind(RDCU_WINDOW_MEMORY, 0xFEBF1000UL, 0x0106UL, 0xFEBF1000UL, 0x0102UL, &b, &c),
             RdcuEhciHeaderCheck(0xFEBF1000UL, 0x0106UL, 0xFEBF1000UL, 0x0102UL, &b2, &c2), "a memory window as RdcuEhciHeaderCheck");
}

/* Design record 0052, section 5.8; question 1212: the hand-back by type. */
static void test_hand_back_hc(void)
{
    static const int points[5] = { RDCU_EHCI_HB_S5, RDCU_EHCI_HB_REMOVE, RDCU_EHCI_HB_START_FAILED,
                                   RDCU_EHCI_HB_STOP, RDCU_EHCI_HB_SURPRISE };
    static const RDCU_EHCI_U32 hcs[3] = { 0x00001104UL, 0x00000004UL, 0xFFFFFFFFUL };
    int p, h, g;
    int agree = 1;

    for (p = 0; p < 5; p++) {
        for (h = 0; h < 3; h++) {
            for (g = 0; g < 2; g++) {
                int want = (g == 0 && p < 3);

                if (RdcuEhciHandBackHc(points[p], g, RDCU_EHCI_HC_UHCI, hcs[h]) != want ||
                    RdcuEhciHandBackHc(points[p], g, RDCU_EHCI_HC_OHCI, hcs[h]) != want) {
                    agree = 0;
                }
                if (RdcuEhciHandBackHc(points[p], g, RDCU_EHCI_HC_EHCI, hcs[h]) != RdcuEhciHandBack(points[p], g, hcs[h]) ||
                    RdcuEhciHandBackHc(points[p], g, RDCU_EHCI_HC_NONE, hcs[h]) != RdcuEhciHandBack(points[p], g, hcs[h])) {
                    agree = 0;
                }
            }
        }
    }
    CHECK_EQ(agree, 1, "every point, HCSPARAMS and gone: a UHCI and an OHCI by the point alone, an EHCI as before");
    CHECK_EQ(RdcuEhciHandBackHc(RDCU_EHCI_HB_S5, 0, RDCU_EHCI_HC_UHCI, 0xFFFFFFFFUL), 1, "a UHCI at S5, HCSPARAMS never read");
    CHECK_EQ(RdcuEhciHandBackHc(RDCU_EHCI_HB_REMOVE, 0, RDCU_EHCI_HC_OHCI, 0x00000683UL), 1, "an OHCI at the remove, its HcControl at that offset not read");
    CHECK_EQ(RdcuEhciHandBackHc(RDCU_EHCI_HB_START_FAILED, 0, RDCU_EHCI_HC_UHCI, 0x0000F000UL), 1, "a UHCI after a failed start");
    CHECK_EQ(RdcuEhciHandBackHc(RDCU_EHCI_HB_STOP, 0, RDCU_EHCI_HC_OHCI, 0), 0, "no hand-back at a rebalance");
    CHECK_EQ(RdcuEhciHandBackHc(RDCU_EHCI_HB_SURPRISE, 0, RDCU_EHCI_HC_UHCI, 0), 0, "no hand-back at a surprise removal");
    CHECK_EQ(RdcuEhciHandBackHc(RDCU_EHCI_HB_REMOVE, 1, RDCU_EHCI_HC_UHCI, 0), 0, "no hand-back after a stop as gone");
    CHECK_EQ(RdcuEhciHandBackHc(RDCU_EHCI_HB_REMOVE, 0, RDCU_EHCI_HC_EHCI, 0x00001104UL), 0, "an EHCI with companions: none, as before");
    CHECK_EQ(RdcuEhciHandBackHc(RDCU_EHCI_HB_REMOVE, 0, RDCU_EHCI_HC_EHCI, 0x00000004UL), 1, "an EHCI without companions, as before");
}

/* Design record 0052, sections 5.6 and 5.8: the root hub's ids, name and
   capabilities by its controller's type. */
static void test_root_type(void)
{
    CHECK_EQ(strcmp(RdcuEhciRootHubId(RDCU_EHCI_HC_UHCI), "USB\\RDCUUHCI_ROOT_HUB"), 0, "a UHCI's root hub id");
    CHECK_EQ(strcmp(RdcuEhciRootHubId(RDCU_EHCI_HC_OHCI), "USB\\RDCUOHCI_ROOT_HUB"), 0, "an OHCI's root hub id");
    CHECK_EQ(strcmp(RdcuEhciRootHubId(RDCU_EHCI_HC_EHCI), "USB\\RDCUEHCI_ROOT_HUB"), 0, "an EHCI's, as before");
    CHECK_EQ(strcmp(RdcuEhciRootHubId(RDCU_EHCI_HC_NONE), RDCU_EHCI_ID_ROOT_HUB), 0, "any other type: the EHCI's");
    CHECK_EQ(strcmp(RdcuEhciRootHubText(RDCU_EHCI_HC_UHCI), "USB Root Hub (RDC)"), 0, "a UHCI's root hub name");
    CHECK_EQ(strcmp(RdcuEhciRootHubText(RDCU_EHCI_HC_OHCI), "USB Root Hub (RDC)"), 0, "an OHCI's root hub name");
    CHECK_EQ(strcmp(RdcuEhciRootHubText(RDCU_EHCI_HC_EHCI), "USB 2.0 Root Hub (RDC)"), 0, "an EHCI's, as before");
    CHECK_EQ(strcmp(RdcuEhciRootHubText(RDCU_EHCI_HC_NONE), "USB 2.0 Root Hub (RDC)"), 0, "any other type: the EHCI's");
    CHECK_EQ(RdcuEhciRootKind(RDCU_EHCI_HC_UHCI), RDCU_EHCI_ROOT_USB1, "a UHCI's root hub is USB 1");
    CHECK_EQ(RdcuEhciRootKind(RDCU_EHCI_HC_OHCI), RDCU_EHCI_ROOT_USB1, "an OHCI's root hub is USB 1");
    CHECK_EQ(RdcuEhciRootKind(RDCU_EHCI_HC_EHCI), RDCU_EHCI_ROOT_USB2, "an EHCI's root hub is USB 2.0");
    CHECK_EQ(RDCU_EHCI_ROOT_USB2, 1, "an EHCI's root hub keeps the value a root hub had");
    CHECK_EQ(RdcuEhciHubCaps(RdcuEhciRootKind(RDCU_EHCI_HC_UHCI), RDCU_EHCI_SPD_HIGH), 0, "a UHCI's root hub: HubIs2xCapable 0");
    CHECK_EQ(RdcuEhciHubCaps(RdcuEhciRootKind(RDCU_EHCI_HC_OHCI), RDCU_EHCI_SPD_FULL), 0, "an OHCI's root hub: HubIs2xCapable 0");
    CHECK_EQ(RdcuEhciHubCaps(RdcuEhciRootKind(RDCU_EHCI_HC_EHCI), RDCU_EHCI_SPD_FULL), 1, "an EHCI's root hub: 1, as before");
    CHECK_EQ(RdcuEhciHubCapsEx(RdcuEhciRootKind(RDCU_EHCI_HC_UHCI), RDCU_EHCI_SPD_HIGH, 1, 1), 0x10, "a UHCI's root hub: root alone");
    CHECK_EQ(RdcuEhciHubCapsEx(RdcuEhciRootKind(RDCU_EHCI_HC_OHCI), RDCU_EHCI_SPD_HIGH, 0, 0), 0x10, "an OHCI's root hub: root alone");
    CHECK_EQ(RdcuEhciHubCapsEx(RdcuEhciRootKind(RDCU_EHCI_HC_EHCI), RDCU_EHCI_SPD_HIGH, 0, 0), 0x13, "an EHCI's root hub, as before");
    CHECK_EQ(RdcuEhciHubCaps(RDCU_EHCI_ROOT_NONE, RDCU_EHCI_SPD_HIGH), 1, "a high-speed hub behind any of them, as before");
    CHECK_EQ(RdcuEhciHubCapsEx(RDCU_EHCI_ROOT_NONE, RDCU_EHCI_SPD_FULL, 0, 0), 0, "a full-speed hub, as before");
}

/* Design record 0052, section 5.4: the OHCI core's setting answered from
   the registry and by default. */
static void test_settings_ohci(void)
{
    RDCU_EHCI_U32 values[RDCU_EHCI_SETTING_COUNT];
    RDCU_EHCI_U8 present[RDCU_EHCI_SETTING_COUNT];
    int row = test_setting_row("RdcUsbOhciOutPackets");
    int i;

    CHECK_EQ(row >= 0, 1, "RdcUsbOhciOutPackets is in the list");
    if (row < 0) {
        return;
    }
    for (i = 0; i < RDCU_EHCI_SETTING_COUNT; i++) {
        values[i] = 7;
        present[i] = 1;
    }
    present[row] = 0;
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbOhciOutPackets", 0, values, present), 0, "not read: the core's default 0");
    present[row] = 1;
    values[row] = 32;
    CHECK_EQ(RdcuEhciSettingAnswer("RdcUsbOhciOutPackets", 0, values, present), 32, "read: 32 passed to the core");
}

static void test_door_route(void)
{
    static const RDCU_EHCI_U32 HubCode[9] = {
        0x220408UL, 0x22040CUL, 0x220448UL, 0x220410UL, 0x220414UL,
        0x220420UL, 0x22043CUL, 0x220440UL, 0x220450UL
    };
    static const RDCU_EHCI_U32 HubWant[9] = {
        RDCU_EHCI_DR_NODE_INFO, RDCU_EHCI_DR_CONN_INFO, RDCU_EHCI_DR_CONN_EX,
        RDCU_EHCI_DR_DESCRIPTOR, RDCU_EHCI_DR_CONN_NAME, RDCU_EHCI_DR_CONN_KEY,
        RDCU_EHCI_DR_HUB_CAPS, RDCU_EHCI_DR_CONN_ATTR, RDCU_EHCI_DR_HUB_CAPS_EX
    };
    static const RDCU_EHCI_U32 Others[8] = {
        0x220438UL, 0x22045CUL, 0x22044CUL, 0x220400UL, 0x220404UL,
        0x220418UL, 0x220454UL, 0x2D0C10UL
    };
    RDCU_EHCI_U32 i;
    RDCU_EHCI_U32 m;
    int bad;

    CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_CTRL, 0x220424UL), RDCU_EHCI_DR_HCD_KEY, "controller: the driver key");
    CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_CTRL, 0x220408UL), RDCU_EHCI_DR_ROOT_NAME, "controller: 0x220408 the root hub's name");
    /* the log's combined export (design record 0064): the controller's alone */
    CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_CTRL, 0x222930UL), RDCU_EHCI_DR_LOGX, "controller: 0x222930 the log's export");
    CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_HUB, 0x222930UL), RDCU_EHCI_DR_REFUSE, "hub: the log's export refused");
    CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_COMP, 0x222930UL), RDCU_EHCI_DR_REFUSE, "composite: the log's export refused");
    CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_CTRL, 0x222931UL), RDCU_EHCI_DR_REFUSE, "controller: the export's code as METHOD_IN_DIRECT refused");
    for (i = 1; i < 9; i++) {
        CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_CTRL, HubCode[i]), RDCU_EHCI_DR_REFUSE, "controller: a hub's code refused");
    }
    for (i = 0; i < 8; i++) {
        CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_CTRL, Others[i]), RDCU_EHCI_DR_REFUSE, "controller: anything else refused");
    }
    for (i = 0; i < 9; i++) {
        CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_HUB, HubCode[i]), HubWant[i], "hub: each of the nine rows");
    }
    CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_HUB, 0x220424UL), RDCU_EHCI_DR_REFUSE, "hub: the controller's driver key refused");
    for (i = 0; i < 8; i++) {
        CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_HUB, Others[i]), RDCU_EHCI_DR_REFUSE, "hub: _EX_V2, RESET_HUB, USER_REQUEST, anything else refused");
    }
    CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_HUB, 0x22045CUL), RDCU_EHCI_DR_REFUSE, "hub: _EX_V2");
    CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_HUB, 0x22044CUL), RDCU_EHCI_DR_REFUSE, "hub: RESET_HUB");
    CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_HUB, 0x220438UL), RDCU_EHCI_DR_REFUSE, "hub: USER_REQUEST");
    for (i = 0; i < 9; i++) {
        CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_COMP, HubCode[i]), RDCU_EHCI_DR_REFUSE, "composite: nothing answered");
    }
    CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_COMP, 0x220424UL), RDCU_EHCI_DR_REFUSE, "composite: the driver key");
    CHECK_EQ(RdcuEhciDoorRoute(7, 0x220408UL), RDCU_EHCI_DR_REFUSE, "a door not named");
    /* METHOD_IN_DIRECT, METHOD_OUT_DIRECT and METHOD_NEITHER forms of every
       answered code, on both doors */
    for (m = 1; m <= 3; m++) {
        bad = 0;
        for (i = 0; i < 9; i++) {
            if (RdcuEhciDoorRoute(RDCU_EHCI_DOOR_HUB, HubCode[i] | m) != RDCU_EHCI_DR_REFUSE) {
                bad++;
            }
            if (RdcuEhciDoorRoute(RDCU_EHCI_DOOR_CTRL, HubCode[i] | m) != RDCU_EHCI_DR_REFUSE) {
                bad++;
            }
        }
        if (RdcuEhciDoorRoute(RDCU_EHCI_DOOR_CTRL, 0x220424UL | m) != RDCU_EHCI_DR_REFUSE) {
            bad++;
        }
        CHECK_EQ(bad, 0, "a code not METHOD_BUFFERED refused on every door");
    }
    CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_CTRL, 0x220408UL | 3), RDCU_EHCI_DR_REFUSE, "METHOD_NEITHER root hub name");
    CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_HUB, 0x220408UL | 3), RDCU_EHCI_DR_REFUSE, "METHOD_NEITHER node information");
    CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_HUB, 0x220410UL | 1), RDCU_EHCI_DR_REFUSE, "METHOD_IN_DIRECT descriptor");
    CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_HUB, 0x22040CUL | 2), RDCU_EHCI_DR_REFUSE, "METHOD_OUT_DIRECT connection");
    CHECK_EQ(RdcuEhciDoorRoute(RDCU_EHCI_DOOR_CTRL, 0x220424UL | 3), RDCU_EHCI_DR_REFUSE, "METHOD_NEITHER driver key");
}

/* The two-call name answer, with the root hub's header (ActualLength
   alone) and a connection's (ConnectionIndex, then ActualLength). */
static void test_door_name(void)
{
    static const RDCU_EHCI_U16 Name[5] = { 'R', 'D', 'C', 'U', '7' };
    RDCU_EHCI_U8 out[40];
    RDCU_EHCI_U32 info;
    RDCU_EHCI_U32 i;
    int bad;

    DoorFill(out, sizeof(out), 0xEE);
    info = 99;
    CHECK_EQ(RdcuEhciDoorName(out, 5, 4, Name, 5, &info), RDCU_EHCI_ST_BUFFER_TOO_SMALL, "header and no character: too small");
    CHECK_EQ(info, 0, "nothing written");
    CHECK_EQ(out[0], 0xEE, "the buffer untouched");
    CHECK_EQ(RdcuEhciDoorName(out, 6, 4, Name, 5, &info), RDCU_EHCI_ST_SUCCESS, "header and one character: success");
    CHECK_EQ(DoorLe32(out, 0), 16, "ActualLength: header, five characters and the NUL");
    CHECK_EQ(DoorLe16(out, 4), 0, "the empty name");
    CHECK_EQ(info, 6, "header and the NUL");
    CHECK_EQ(out[6], 0xEE, "nothing past the empty name");
    DoorFill(out, sizeof(out), 0xEE);
    CHECK_EQ(RdcuEhciDoorName(out, 15, 4, Name, 5, &info), RDCU_EHCI_ST_SUCCESS, "one byte short of the whole");
    CHECK_EQ(DoorLe32(out, 0), 16, "ActualLength");
    CHECK_EQ(DoorLe16(out, 4), 0, "still the empty name");
    CHECK_EQ(info, 6, "header-only answer");
    DoorFill(out, sizeof(out), 0xEE);
    CHECK_EQ(RdcuEhciDoorName(out, 16, 4, Name, 5, &info), RDCU_EHCI_ST_SUCCESS, "the whole name");
    CHECK_EQ(info, 16, "all of it");
    CHECK_EQ(DoorLe32(out, 0), 16, "ActualLength");
    bad = 0;
    for (i = 0; i < 5; i++) {
        if (DoorLe16(out, 4 + i * 2) != Name[i]) {
            bad++;
        }
    }
    CHECK_EQ(bad, 0, "the characters, little-endian");
    CHECK_EQ(DoorLe16(out, 14), 0, "the NUL");
    CHECK_EQ(out[16], 0xEE, "nothing past it");

    /* a connection's: the ConnectionIndex in front is the request's */
    DoorFill(out, sizeof(out), 0xEE);
    out[0] = 3;
    out[1] = 0;
    out[2] = 0;
    out[3] = 0;
    CHECK_EQ(RdcuEhciDoorName(out, 9, 8, Name, 5, &info), RDCU_EHCI_ST_BUFFER_TOO_SMALL, "connection: too small");
    CHECK_EQ(RdcuEhciDoorName(out, 10, 8, Name, 5, &info), RDCU_EHCI_ST_SUCCESS, "connection: header only");
    CHECK_EQ(DoorLe32(out, 0), 3, "ConnectionIndex kept");
    CHECK_EQ(DoorLe32(out, 4), 20, "ActualLength after it");
    CHECK_EQ(info, 10, "header and the NUL");
    CHECK_EQ(RdcuEhciDoorName(out, 40, 8, Name, 5, &info), RDCU_EHCI_ST_SUCCESS, "connection: whole");
    CHECK_EQ(info, 20, "header, name and NUL");
    CHECK_EQ(DoorLe16(out, 8), 'R', "first character");
    CHECK_EQ(DoorLe32(out, 0), 3, "ConnectionIndex still kept");
    /* the empty name of a connection that is not a hub */
    CHECK_EQ(RdcuEhciDoorName(out, 40, 8, Name, 0, &info), RDCU_EHCI_ST_SUCCESS, "the empty name");
    CHECK_EQ(DoorLe32(out, 4), 10, "ActualLength of the empty name");
    CHECK_EQ(info, 10, "header and the NUL");
}

static int DoorStrIs(const RDCU_EHCI_U16 *S, const char *Want)
{
    RDCU_EHCI_U32 i;

    for (i = 0; Want[i] != 0; i++) {
        if (S[i] != (RDCU_EHCI_U16)(unsigned char)Want[i]) {
            return 0;
        }
    }
    return S[i] == 0;
}

static void test_door_format(void)
{
    RDCU_EHCI_U16 out[48];

    CHECK_EQ(RdcuEhciDoorFormat(out, 48, "\\DosDevices\\", "RDCUEHRH", 0), 21, "prefix, stem and 0");
    CHECK(DoorStrIs(out, "\\DosDevices\\RDCUEHRH0"), "the name with 0");
    CHECK_EQ(RdcuEhciDoorFormat(out, 48, "", "RDCUEHRH", 12345), 13, "multi-digit");
    CHECK(DoorStrIs(out, "RDCUEHRH12345"), "digits most significant first");
    CHECK_EQ(RdcuEhciDoorFormat(out, 48, "", "X", 4294967295UL), 11, "the largest number");
    CHECK(DoorStrIs(out, "X4294967295"), "ten digits");
    CHECK_EQ(RdcuEhciDoorFormat(out, 14, "", "RDCUEHRH", 12345), 13, "exactly fits with its NUL");
    CHECK(DoorStrIs(out, "RDCUEHRH12345"), "the name that just fits");
    CHECK_EQ(RdcuEhciDoorFormat(out, 13, "", "RDCUEHRH", 12345), 0, "one short: the NUL does not fit");
    CHECK_EQ(RdcuEhciDoorFormat(out, 5, "\\DosDevices\\", "RDCUEHRH", 0), 0, "the prefix does not fit");
    CHECK_EQ(RdcuEhciDoorFormat(out, 9, "", "RDCUEHRH", 0), 0, "the digit does not fit");
    CHECK_EQ(RdcuEhciDoorFormat(out, 10, "", "RDCUEHRH", 0), 9, "the digit and its NUL fit");
}

static void test_door_node_info(void)
{
    static const RDCU_EHCI_U8 Hub[9] = { 9, 0x29, 4, 0xE9, 0x01, 0x32, 0x64, 0x00, 0xFF };
    RDCU_EHCI_U8 bad9[9];
    RDCU_EHCI_HUBDESC d;
    RDCU_EHCI_U8 out[0x50];
    RDCU_EHCI_U32 info;
    RDCU_EHCI_U32 i;
    int nz;

    RdcuEhciRootHubDesc(6, &d);
    CHECK_EQ(d.Ports, 6, "root: its ports");
    CHECK_EQ(d.Characteristics, 0x0009, "root: wHubCharacteristics 0009h");
    CHECK_EQ(d.PowerGood, 10, "root: bPwrOn2PwrGood 10");
    CHECK_EQ(d.Current, 0, "root: no controller current");
    DoorFill(out, sizeof(out), 0xEE);
    info = 99;
    CHECK_EQ(RdcuEhciNodeInfo(out, 0x4B, &d, 0, &info), RDCU_EHCI_ST_BUFFER_TOO_SMALL, "one byte short");
    CHECK_EQ(info, 0, "nothing written");
    CHECK_EQ(out[0], 0xEE, "untouched");
    CHECK_EQ(RdcuEhciNodeInfo(out, 0x4C, &d, 0, &info), RDCU_EHCI_ST_SUCCESS, "root hub of 6 ports");
    CHECK_EQ(info, 0x4C, "all 4Ch bytes");
    CHECK_EQ(DoorLe32(out, 0), 0, "NodeType UsbHub");
    CHECK_EQ(out[4], 9, "bDescriptorLength: 7 and two one-byte masks");
    CHECK_EQ(out[5], 0x29, "the hub descriptor type");
    CHECK_EQ(out[6], 6, "bNumberOfPorts");
    CHECK_EQ(DoorLe16(out, 7), 0x0009, "wHubCharacteristics");
    CHECK_EQ(out[9], 10, "bPwrOn2PwrGood");
    CHECK_EQ(out[10], 0, "bHubControlCurrent");
    nz = 0;
    for (i = 11; i < 75; i++) {
        if (out[i] != 0) {
            nz++;
        }
    }
    CHECK_EQ(nz, 0, "the masks and the rest zero");
    CHECK_EQ(out[75], 0, "HubIsBusPowered FALSE");
    CHECK_EQ(out[0x4C], 0xEE, "nothing past 4Ch");

    /* a hub from its descriptor, bus-powered */
    CHECK_EQ(RdcuEhciHubDescParse(Hub, 9, 2, &d), 1, "a hub descriptor read");
    CHECK_EQ(d.Ports, 4, "bNbrPorts");
    CHECK_EQ(d.Characteristics, 0x01E9, "wHubCharacteristics");
    CHECK_EQ(d.PowerGood, 0x32, "bPwrOn2PwrGood");
    CHECK_EQ(d.Current, 0x64, "bHubContrCurrent");
    CHECK_EQ(RdcuEhciBusPowered(0x80), 1, "self-powered bit clear: bus-powered");
    CHECK_EQ(RdcuEhciBusPowered(0xC0), 0, "self-powered bit set");
    CHECK_EQ(RdcuEhciBusPowered(0xE0), 0, "self-powered with remote wakeup");
    DoorFill(out, sizeof(out), 0xEE);
    CHECK_EQ(RdcuEhciNodeInfo(out, 0x50, &d, RdcuEhciBusPowered(0x80), &info), RDCU_EHCI_ST_SUCCESS, "a hub");
    CHECK_EQ(info, 0x4C, "4Ch whatever the room");
    CHECK_EQ(out[4], 9, "4 ports: one-byte masks");
    CHECK_EQ(out[6], 4, "its ports");
    CHECK_EQ(out[7], 0xE9, "characteristics low");
    CHECK_EQ(out[8], 0x01, "characteristics high");
    CHECK_EQ(out[9], 0x32, "power good as read");
    CHECK_EQ(out[10], 0x64, "current as read");
    CHECK_EQ(out[75], 1, "HubIsBusPowered TRUE");
    CHECK_EQ(out[0x4C], 0xEE, "nothing past 4Ch");

    /* the masks' size by port count */
    d.Ports = 7;
    RdcuEhciNodeInfo(out, 0x4C, &d, 0, &info);
    CHECK_EQ(out[4], 9, "7 ports and the hub's bit in one byte");
    d.Ports = 8;
    RdcuEhciNodeInfo(out, 0x4C, &d, 0, &info);
    CHECK_EQ(out[4], 11, "8 ports: two-byte masks");
    d.Ports = 300;
    RdcuEhciNodeInfo(out, 0x4C, &d, 0, &info);
    CHECK_EQ(out[6], 255, "ports clamped to a byte");
    CHECK_EQ(out[4], 71, "masks of 255 ports");

    /* a read that failed: the fallback ports and zeros */
    for (i = 0; i < 9; i++) {
        bad9[i] = Hub[i];
    }
    CHECK_EQ(RdcuEhciHubDescParse(Hub, 6, 3, &d), 0, "six bytes");
    CHECK_EQ(d.Ports, 3, "the fallback ports");
    CHECK_EQ(d.Characteristics, 0, "no characteristics");
    CHECK_EQ(d.PowerGood, 0, "no power good");
    CHECK_EQ(d.Current, 0, "no current");
    CHECK_EQ(RdcuEhciHubDescParse(Hub, 7, 3, &d), 0, "bLength 9 past the 7 that arrived");
    CHECK_EQ(RdcuEhciHubDescParse(Hub, 8, 3, &d), 0, "bLength 9 past 8");
    CHECK_EQ(RdcuEhciHubDescParse(0, 9, 3, &d), 0, "no data");
    bad9[1] = 0x2A;
    CHECK_EQ(RdcuEhciHubDescParse(bad9, 9, 3, &d), 0, "a SuperSpeed hub's type");
    bad9[1] = 0x29;
    bad9[0] = 6;
    CHECK_EQ(RdcuEhciHubDescParse(bad9, 9, 3, &d), 0, "bLength below 7");
    bad9[0] = 7;
    CHECK_EQ(RdcuEhciHubDescParse(bad9, 7, 3, &d), 1, "bLength 7 in exactly 7 bytes");
    CHECK_EQ(d.Ports, 4, "its ports");
    CHECK_EQ(RdcuEhciHubDescParse(Hub, 6, 3, &d), 0, "failed again");
    DoorFill(out, sizeof(out), 0xEE);
    CHECK_EQ(RdcuEhciNodeInfo(out, 0x4C, &d, 1, &info), RDCU_EHCI_ST_SUCCESS, "a hub whose read failed");
    CHECK_EQ(out[6], 3, "USB_DEV.HubPorts");
    CHECK_EQ(out[4], 9, "masks of 3 ports");
    CHECK_EQ(DoorLe16(out, 7), 0, "characteristics 0");
    CHECK_EQ(out[9], 0, "power good 0");
    CHECK_EQ(out[10], 0, "current 0");
    CHECK_EQ(out[75], 1, "bus-powered still from its configuration");
}

static void DoorConnSet(RDCU_EHCI_CONN *C, RDCU_EHCI_U32 Status, RDCU_EHCI_U32 Speed,
                        RDCU_EHCI_U32 Pipes)
{
    RDCU_EHCI_U32 i;
    RDCU_EHCI_U32 j;

    C->Status = Status;
    for (i = 0; i < 18; i++) {
        C->DevDesc[i] = (RDCU_EHCI_U8)(0x40 + i);
    }
    C->DevDesc[0] = 18;
    C->DevDesc[1] = 1;
    C->ConfigValue = 1;
    C->Speed = Speed;
    C->IsHub = 0;
    C->Address = 0x0105;
    C->Pipes = Pipes;
    for (i = 0; i < RDCU_EHCI_CONN_PIPES; i++) {
        C->Pipe[i][0] = 7;
        C->Pipe[i][1] = 5;
        for (j = 2; j < 7; j++) {
            C->Pipe[i][j] = (RDCU_EHCI_U8)(i * 8 + j);
        }
    }
}

static RDCU_EHCI_U8 DoorSpeedByte(int Ex, RDCU_EHCI_U32 Status, RDCU_EHCI_U32 Speed)
{
    RDCU_EHCI_CONN c;
    RDCU_EHCI_U8 buf[64];
    RDCU_EHCI_U32 info;

    DoorConnSet(&c, Status, Speed, 0);
    DoorFill(buf, sizeof(buf), 0xEE);
    buf[0] = 1;
    buf[1] = buf[2] = buf[3] = 0;
    RdcuEhciConnInfo(buf, 4, 64, Ex, &c, &info);
    return buf[23];
}

static void test_door_conn_info(void)
{
    RDCU_EHCI_CONN c;
    RDCU_EHCI_U8 buf[400];
    RDCU_EHCI_U32 info;
    RDCU_EHCI_U32 i;
    int bad;

    DoorConnSet(&c, RDCU_EHCI_CONN_CONNECTED, RDCU_EHCI_SPD_HIGH, 2);
    c.IsHub = 1;
    DoorFill(buf, sizeof(buf), 0xEE);
    buf[0] = 3;
    buf[1] = buf[2] = buf[3] = 0;
    info = 99;
    CHECK_EQ(RdcuEhciConnInfo(buf, 3, 400, 0, &c, &info), RDCU_EHCI_ST_BUFFER_TOO_SMALL, "input below 4");
    CHECK_EQ(info, 0, "nothing written");
    CHECK_EQ(RdcuEhciConnInfo(buf, 4, 34, 0, &c, &info), RDCU_EHCI_ST_BUFFER_TOO_SMALL, "output below the fixed part");
    CHECK_EQ(buf[4], 0xEE, "untouched");
    CHECK_EQ(RdcuEhciConnInfo(buf, 4, 35 + 2 * 11, 0, &c, &info), RDCU_EHCI_ST_SUCCESS, "two pipes, room for two");
    CHECK_EQ(info, 57, "35 and two records");
    CHECK_EQ(DoorLe32(buf, 0), 3, "ConnectionIndex kept");
    bad = 0;
    for (i = 0; i < 18; i++) {
        if (buf[4 + i] != c.DevDesc[i]) {
            bad++;
        }
    }
    CHECK_EQ(bad, 0, "the device descriptor at 4");
    CHECK_EQ(buf[22], 1, "CurrentConfigurationValue");
    CHECK_EQ(buf[23], 0, "LowSpeed FALSE for high speed");
    CHECK_EQ(buf[24], 1, "DeviceIsHub");
    CHECK_EQ(DoorLe16(buf, 25), 0x0105, "DeviceAddress, a USHORT");
    CHECK_EQ(DoorLe32(buf, 27), 2, "NumberOfOpenPipes");
    CHECK_EQ(DoorLe32(buf, 31), RDCU_EHCI_CONN_CONNECTED, "ConnectionStatus");
    bad = 0;
    for (i = 0; i < 7; i++) {
        if (buf[35 + i] != c.Pipe[0][i] || buf[46 + i] != c.Pipe[1][i]) {
            bad++;
        }
    }
    CHECK_EQ(bad, 0, "the endpoint descriptors at 35 and 46");
    CHECK_EQ(DoorLe32(buf, 42), 0, "ScheduleOffset 0");
    CHECK_EQ(DoorLe32(buf, 53), 0, "ScheduleOffset 0, the second");
    CHECK_EQ(buf[57], 0xEE, "nothing past the records");

    /* the fixed part zeroed past the index: a device not connected */
    DoorConnSet(&c, RDCU_EHCI_CONN_NONE, RDCU_EHCI_SPD_LOW, 0);
    for (i = 0; i < 18; i++) {
        c.DevDesc[i] = 0;
    }
    c.ConfigValue = 0;
    c.Address = 0;
    DoorFill(buf, sizeof(buf), 0xEE);
    buf[0] = 2;
    buf[1] = buf[2] = buf[3] = 0;
    CHECK_EQ(RdcuEhciConnInfo(buf, 4, 400, 1, &c, &info), RDCU_EHCI_ST_SUCCESS, "no device");
    CHECK_EQ(info, 35, "the fixed part alone");
    bad = 0;
    for (i = 4; i < 35; i++) {
        if (buf[i] != 0) {
            bad++;
        }
    }
    CHECK_EQ(bad, 0, "every byte of the fixed part 0");
    CHECK_EQ(buf[35], 0xEE, "no record");

    /* the speed byte, both forms */
    CHECK_EQ(DoorSpeedByte(0, RDCU_EHCI_CONN_CONNECTED, RDCU_EHCI_SPD_LOW), 1, "plain: low speed TRUE");
    CHECK_EQ(DoorSpeedByte(0, RDCU_EHCI_CONN_CONNECTED, RDCU_EHCI_SPD_FULL), 0, "plain: full speed FALSE");
    CHECK_EQ(DoorSpeedByte(0, RDCU_EHCI_CONN_CONNECTED, RDCU_EHCI_SPD_HIGH), 0, "plain: high speed FALSE");
    CHECK_EQ(DoorSpeedByte(0, RDCU_EHCI_CONN_NONE, RDCU_EHCI_SPD_LOW), 0, "plain: no device FALSE");
    CHECK_EQ(DoorSpeedByte(1, RDCU_EHCI_CONN_CONNECTED, RDCU_EHCI_SPD_LOW), 0, "_EX: low 0");
    CHECK_EQ(DoorSpeedByte(1, RDCU_EHCI_CONN_CONNECTED, RDCU_EHCI_SPD_FULL), 1, "_EX: full 1");
    CHECK_EQ(DoorSpeedByte(1, RDCU_EHCI_CONN_CONNECTED, RDCU_EHCI_SPD_HIGH), 2, "_EX: high 2");
    CHECK_EQ(DoorSpeedByte(1, RDCU_EHCI_CONN_NONE, RDCU_EHCI_SPD_HIGH), 0, "_EX: no device 0");
    CHECK_EQ(DoorSpeedByte(1, RDCU_EHCI_CONN_FAILED, RDCU_EHCI_SPD_FULL), 0, "_EX: failed enumeration 0");

    /* the pipe count past the room */
    DoorConnSet(&c, RDCU_EHCI_CONN_CONNECTED, RDCU_EHCI_SPD_HIGH, 3);
    DoorFill(buf, sizeof(buf), 0xEE);
    buf[0] = 1;
    buf[1] = buf[2] = buf[3] = 0;
    CHECK_EQ(RdcuEhciConnInfo(buf, 4, 35 + 2 * 11 + 10, 1, &c, &info), RDCU_EHCI_ST_SUCCESS, "three pipes, room for two and a part");
    CHECK_EQ(info, 57, "two records");
    CHECK_EQ(DoorLe32(buf, 27), 3, "the count stays the device's");
    CHECK_EQ(buf[57], 0xEE, "the third not written");
    DoorFill(buf, sizeof(buf), 0xEE);
    CHECK_EQ(RdcuEhciConnInfo(buf, 4, 35 + 2 * 11 - 1, 1, &c, &info), RDCU_EHCI_ST_SUCCESS, "a byte short of two");
    CHECK_EQ(info, 46, "one record");
    CHECK_EQ(buf[46], 0xEE, "the second not written");
    CHECK_EQ(RdcuEhciConnInfo(buf, 4, 35 + 3 * 11, 1, &c, &info), RDCU_EHCI_ST_SUCCESS, "exactly three");
    CHECK_EQ(info, 68, "three records");
    CHECK_EQ(RdcuEhciConnInfo(buf, 4, 35, 1, &c, &info), RDCU_EHCI_ST_SUCCESS, "the fixed part exactly");
    CHECK_EQ(info, 35, "no record");
    CHECK_EQ(DoorLe32(buf, 27), 3, "the count still the device's");
    /* more than 30 open pipes: 30 records at most */
    c.Pipes = 33;
    CHECK_EQ(RdcuEhciConnInfo(buf, 4, 400, 1, &c, &info), RDCU_EHCI_ST_SUCCESS, "33 pipes");
    CHECK_EQ(info, 35 + 30 * 11, "30 records");
    CHECK_EQ(DoorLe32(buf, 27), 33, "the count 33");
    CHECK_EQ(buf[35 + 29 * 11 + 2], c.Pipe[29][2], "the thirtieth record");
    CHECK_EQ(buf[35 + 30 * 11], 0xEE, "no thirty-first");

    /* the port a request names */
    buf[0] = 0x04;
    buf[1] = 0x03;
    buf[2] = 0x02;
    buf[3] = 0x01;
    CHECK_EQ(RdcuEhciDoorPort(buf, 4), 0x01020304UL, "the first ULONG");
    CHECK_EQ(RdcuEhciDoorPort(buf, 3), 0, "a short input");
    CHECK_EQ(RdcuEhciDoorPort(0, 4), 0, "no buffer");
}

static void test_door_conn_attr(void)
{
    RDCU_EHCI_U8 buf[16];
    RDCU_EHCI_U32 info;

    DoorFill(buf, sizeof(buf), 0xEE);
    buf[0] = 5;
    buf[1] = buf[2] = buf[3] = 0;
    info = 99;
    CHECK_EQ(RdcuEhciConnAttr(buf, 3, 12, 1, &info), RDCU_EHCI_ST_BUFFER_TOO_SMALL, "input below 4");
    CHECK_EQ(info, 0, "nothing");
    CHECK_EQ(RdcuEhciConnAttr(buf, 4, 11, 1, &info), RDCU_EHCI_ST_BUFFER_TOO_SMALL, "output below 12");
    CHECK_EQ(buf[4], 0xEE, "untouched");
    CHECK_EQ(RdcuEhciConnAttr(buf, 4, 12, RDCU_EHCI_CONN_CONNECTED, &info), RDCU_EHCI_ST_SUCCESS, "answered");
    CHECK_EQ(info, 12, "12 bytes");
    CHECK_EQ(DoorLe32(buf, 0), 5, "ConnectionIndex kept");
    CHECK_EQ(DoorLe32(buf, 4), RDCU_EHCI_CONN_CONNECTED, "ConnectionStatus");
    CHECK_EQ(DoorLe32(buf, 8), 0, "PortAttributes 0");
    CHECK_EQ(buf[12], 0xEE, "nothing past 12");
    CHECK_EQ(RdcuEhciConnAttr(buf, 4, 16, RDCU_EHCI_CONN_NONE, &info), RDCU_EHCI_ST_SUCCESS, "no device");
    CHECK_EQ(DoorLe32(buf, 4), 0, "NoDeviceConnected");
}

static void test_door_caps(void)
{
    RDCU_EHCI_U8 out[8];
    RDCU_EHCI_U32 info;

    CHECK_EQ(RdcuEhciHubCaps(1, RDCU_EHCI_SPD_HIGH), 1, "root hub 2.x capable");
    CHECK_EQ(RdcuEhciHubCaps(1, RDCU_EHCI_SPD_FULL), 1, "root hub whatever its speed field");
    CHECK_EQ(RdcuEhciHubCaps(0, RDCU_EHCI_SPD_HIGH), 1, "a high-speed hub");
    CHECK_EQ(RdcuEhciHubCaps(0, RDCU_EHCI_SPD_FULL), 0, "a full-speed hub");
    CHECK_EQ(RdcuEhciHubCaps(0, RDCU_EHCI_SPD_LOW), 0, "low speed");
    CHECK_EQ(RdcuEhciHubCapsEx(1, RDCU_EHCI_SPD_HIGH, 0, 0), 0x13, "root: capable, high speed, root");
    CHECK_EQ(RdcuEhciHubCapsEx(1, RDCU_EHCI_SPD_HIGH, 1, 0), 0x13, "root: no multiple TT ever");
    CHECK_EQ(RdcuEhciHubCapsEx(0, RDCU_EHCI_SPD_HIGH, 0, 0), 0x3, "a high-speed hub, single TT");
    CHECK_EQ(RdcuEhciHubCapsEx(0, RDCU_EHCI_SPD_HIGH, 1, 0), 0x7, "a high-speed hub, multiple TT capable, not on");
    CHECK_EQ(RdcuEhciHubCapsEx(0, RDCU_EHCI_SPD_FULL, 0, 0), 0, "a full-speed hub");
    CHECK_EQ(RdcuEhciHubCapsEx(0, RDCU_EHCI_SPD_FULL, 1, 0), 0, "a full-speed hub claiming multiple TT");
    CHECK_EQ(RdcuEhciHubCapsEx(0, RDCU_EHCI_SPD_HIGH, 1, 1), 0xF, "a high-speed hub, multiple TT selected (HubMtt)");
    CHECK_EQ(RdcuEhciHubCapsEx(0, RDCU_EHCI_SPD_HIGH, 0, 1), 0x3, "not capable: on is not read");
    CHECK_EQ(RdcuEhciHubCapsEx(1, RDCU_EHCI_SPD_HIGH, 1, 1), 0x13, "root: no multiple TT even so");
    CHECK_EQ(RdcuEhciHubCapsEx(0, RDCU_EHCI_SPD_FULL, 1, 1), 0, "full speed: nothing");
    DoorFill(out, sizeof(out), 0xEE);
    info = 99;
    CHECK_EQ(RdcuEhciDoorUlong(out, 3, 0x13, &info), RDCU_EHCI_ST_BUFFER_TOO_SMALL, "below 4");
    CHECK_EQ(info, 0, "nothing");
    CHECK_EQ(out[0], 0xEE, "untouched");
    CHECK_EQ(RdcuEhciDoorUlong(out, 8, 0x01020304UL, &info), RDCU_EHCI_ST_SUCCESS, "a ULONG");
    CHECK_EQ(info, 4, "4 bytes");
    CHECK_EQ(DoorLe32(out, 0), 0x01020304UL, "little-endian");
    CHECK_EQ(out[4], 0xEE, "nothing past 4");
}

static void DoorDescReq(RDCU_EHCI_U8 *B, RDCU_EHCI_U32 Port, RDCU_EHCI_U32 Value,
                        RDCU_EHCI_U32 Index, RDCU_EHCI_U32 Length)
{
    B[0] = (RDCU_EHCI_U8)(Port & 0xFF);
    B[1] = (RDCU_EHCI_U8)((Port >> 8) & 0xFF);
    B[2] = (RDCU_EHCI_U8)((Port >> 16) & 0xFF);
    B[3] = (RDCU_EHCI_U8)((Port >> 24) & 0xFF);
    B[4] = 0x80;
    B[5] = 6;
    B[6] = (RDCU_EHCI_U8)(Value & 0xFF);
    B[7] = (RDCU_EHCI_U8)(Value >> 8);
    B[8] = (RDCU_EHCI_U8)(Index & 0xFF);
    B[9] = (RDCU_EHCI_U8)(Index >> 8);
    B[10] = (RDCU_EHCI_U8)(Length & 0xFF);
    B[11] = (RDCU_EHCI_U8)(Length >> 8);
}

static void test_door_desc(void)
{
    RDCU_EHCI_U8 req[12];
    RDCU_EHCI_DPLAN p;
    RDCU_EHCI_U32 whole;
    RDCU_EHCI_U32 hub;

    DoorDescReq(req, 2, 0x0200, 0x0409, 9);
    CHECK_EQ(RdcuEhciDescPlan(req, 12, 21, &p), RDCU_EHCI_ST_SUCCESS, "the Power tab's request");
    CHECK_EQ(p.Port, 2, "the port");
    CHECK_EQ(p.Value, 0x0200, "wValue");
    CHECK_EQ(p.Index, 0x0409, "wIndex");
    CHECK_EQ(p.Length, 9, "wLength");
    CHECK_EQ(RdcuEhciDescPlan(req, 12, 20, &p), RDCU_EHCI_ST_BUFFER_TOO_SMALL, "wLength a byte past the room");
    CHECK_EQ(p.Length, 0, "no length on a refusal");
    CHECK_EQ(RdcuEhciDescPlan(req, 11, 21, &p), RDCU_EHCI_ST_BUFFER_TOO_SMALL, "input shorter than the request");
    CHECK_EQ(RdcuEhciDescPlan(req, 12, 11, &p), RDCU_EHCI_ST_BUFFER_TOO_SMALL, "output shorter than the request");
    CHECK_EQ(RdcuEhciDescPlan(0, 12, 21, &p), RDCU_EHCI_ST_BUFFER_TOO_SMALL, "no buffer");
    DoorDescReq(req, 1, 0x0300, 0, 0);
    CHECK_EQ(RdcuEhciDescPlan(req, 12, 12, &p), RDCU_EHCI_ST_SUCCESS, "wLength 0 in the request alone");
    req[4] = 0x23;
    req[5] = 0x99;
    DoorDescReq(req, 1, 0x0100, 0, 18);
    req[4] = 0x23;
    req[5] = 0x99;
    CHECK_EQ(RdcuEhciDescPlan(req, 12, 30, &p), RDCU_EHCI_ST_SUCCESS, "bmRequest and bRequest not read");
    CHECK_EQ(p.Length, 18, "its length");
    DoorDescReq(req, 1, 0x0200, 0, 9);
    RdcuEhciDescPlan(req, 12, 21, &p);
    CHECK_EQ(RdcuEhciDescInfo(&p, 9), 21, "12 and the bytes");
    CHECK_EQ(RdcuEhciDescInfo(&p, 4), 16, "a short answer");
    CHECK_EQ(RdcuEhciDescInfo(&p, 40), 21, "never past wLength");
    CHECK_EQ(RdcuEhciDescInfo(&p, 0), 12, "nothing received");

    /* a whole device whose chosen index is 0 */
    whole = RDCU_EHCI_DHAS_DEVICE | RDCU_EHCI_DHAS_CONFIG | RDCU_EHCI_DHAS_FUNC;
    CHECK_EQ(RdcuEhciDescRoute(0x0100, 0, whole), RDCU_EHCI_DSRC_DEVDESC, "index 0: device descriptor the copy");
    CHECK_EQ(RdcuEhciDescRoute(0x0200, 0, whole), RDCU_EHCI_DSRC_CONFIG, "index 0: configuration 0 the copy");
    CHECK_EQ(RdcuEhciDescRoute(0x0201, 0, whole), RDCU_EHCI_DSRC_FUNC, "index 0: configuration 1 forwarded");
    CHECK_EQ(RdcuEhciDescRoute(0x0302, 0, whole), RDCU_EHCI_DSRC_FUNC, "index 0: a string forwarded");
    CHECK_EQ(RdcuEhciDescRoute(0x0300, 0, whole), RDCU_EHCI_DSRC_FUNC, "index 0: string 0 is not a configuration");
    CHECK_EQ(RdcuEhciDescRoute(0x0102, 2, whole), RDCU_EHCI_DSRC_FUNC, "a device descriptor index other than 0 forwarded");
    /* chosen index 2 */
    CHECK_EQ(RdcuEhciDescRoute(0x0200, 2, whole), RDCU_EHCI_DSRC_FUNC, "index 2: configuration 0 forwarded");
    CHECK_EQ(RdcuEhciDescRoute(0x0202, 2, whole), RDCU_EHCI_DSRC_CONFIG, "index 2: configuration 2 the copy");
    CHECK_EQ(RdcuEhciDescRoute(0x0100, 2, whole), RDCU_EHCI_DSRC_DEVDESC, "index 2: device descriptor the copy");
    CHECK_EQ(RdcuEhciDescRoute(0x0302, 2, whole), RDCU_EHCI_DSRC_FUNC, "index 2: string 2 not a configuration");
    /* the copy held only when kept */
    CHECK_EQ(RdcuEhciDescRoute(0x0200, 0, RDCU_EHCI_DHAS_DEVICE | RDCU_EHCI_DHAS_FUNC), RDCU_EHCI_DSRC_FUNC, "no copy: forwarded");
    CHECK_EQ(RdcuEhciDescRoute(0x0200, 0, RDCU_EHCI_DHAS_DEVICE), RDCU_EHCI_DSRC_GONE, "no copy, no function, no hub: gone");
    /* a split function: every index but the chosen forwarded */
    CHECK_EQ(RdcuEhciDescRoute(0x0200, 1, whole), RDCU_EHCI_DSRC_FUNC, "split, index 1: configuration 0 forwarded");
    CHECK_EQ(RdcuEhciDescRoute(0x0201, 1, whole), RDCU_EHCI_DSRC_CONFIG, "split, index 1: configuration 1 the copy");
    CHECK_EQ(RdcuEhciDescRoute(0x0202, 1, whole), RDCU_EHCI_DSRC_FUNC, "split, index 1: configuration 2 forwarded");
    /* a hub */
    hub = RDCU_EHCI_DHAS_DEVICE | RDCU_EHCI_DHAS_CONFIG | RDCU_EHCI_DHAS_HUB;
    CHECK_EQ(RdcuEhciDescRoute(0x0100, 0, hub), RDCU_EHCI_DSRC_DEVDESC, "hub: device descriptor the copy");
    CHECK_EQ(RdcuEhciDescRoute(0x0200, 0, hub), RDCU_EHCI_DSRC_CONFIG, "hub: configuration the copy");
    CHECK_EQ(RdcuEhciDescRoute(0x0201, 0, hub), RDCU_EHCI_DSRC_HUB, "hub: configuration 1 by UsbControl");
    CHECK_EQ(RdcuEhciDescRoute(0x0301, 0, hub), RDCU_EHCI_DSRC_HUB, "hub: a string by UsbControl");
    CHECK_EQ(RdcuEhciDescRoute(0x0301, 0, hub | RDCU_EHCI_DHAS_FUNC), RDCU_EHCI_DSRC_HUB, "hub first");
    /* no device, gone */
    CHECK_EQ(RdcuEhciDescRoute(0x0100, 0, 0), RDCU_EHCI_DSRC_NONE, "no device");
    CHECK_EQ(RdcuEhciDescRoute(0x0100, 0, RDCU_EHCI_DHAS_FUNC | RDCU_EHCI_DHAS_HUB | RDCU_EHCI_DHAS_CONFIG), RDCU_EHCI_DSRC_NONE, "nothing without the device");
    CHECK_EQ(RdcuEhciDescRoute(0x0302, 0, RDCU_EHCI_DHAS_DEVICE), RDCU_EHCI_DSRC_GONE, "neither function nor hub");
    CHECK_EQ(RdcuEhciDescRoute(0x0100, 0, RDCU_EHCI_DHAS_DEVICE), RDCU_EHCI_DSRC_DEVDESC, "the device descriptor still the copy");
    CHECK_EQ(RdcuEhciDescRoute(0x0200, 0, RDCU_EHCI_DHAS_DEVICE | RDCU_EHCI_DHAS_CONFIG), RDCU_EHCI_DSRC_CONFIG, "the chosen copy still");
}

/*
 * The holders of a forwarded request's references, simulated: each event
 * the door's paths make, with what each path does with the answer (take
 * the outer request, drop a reference), counting the outer request's
 * completions, the frees and any touch after the free.
 */
typedef struct _FWDSIM {
    RDCU_EHCI_FWD F;
    int Outer;          /* times the outer request was taken */
    int Freed;          /* times the last drop answered 1 */
    int Late;           /* events on a freed context */
    int Unlinked;       /* a last drop that left the context linked */
} FWDSIM;

static void SimInit(FWDSIM *S)
{
    RdcuEhciFwdInit(&S->F);
    S->Outer = 0;
    S->Freed = 0;
    S->Late = 0;
    S->Unlinked = 0;
}

static void SimTouch(FWDSIM *S)
{
    if (S->Freed) {
        S->Late++;
    }
}

static void SimTake(FWDSIM *S, int Took)
{
    SimTouch(S);
    if (Took) {
        S->Outer++;
    }
}

static void SimDrop(FWDSIM *S)
{
    SimTouch(S);
    if (RdcuEhciFwdDrop(&S->F)) {
        S->Freed++;
        if (S->F.Linked) {
            S->Unlinked++;
        }
    }
}

/* The owner's part when a path takes the outer request: complete it, then
   drop the owner's reference. */
static void SimOwner(FWDSIM *S, int Took)
{
    SimTake(S, Took);
    if (Took) {
        SimDrop(S);
    }
}

#define SIM_END(S, what) SimEnd((S), (what), __FILE__, __LINE__)

static void SimEnd(FWDSIM *S, const char *What, const char *File, int Line)
{
    check_eq_impl((check_eq_t)S->Outer, 1, What, File, Line);
    check_eq_impl((check_eq_t)S->Freed, 1, What, File, Line);
    check_eq_impl((check_eq_t)S->Late, 0, What, File, Line);
    check_eq_impl((check_eq_t)S->Unlinked, 0, What, File, Line);
    check_eq_impl((check_eq_t)S->F.Linked, 0, What, File, Line);
    check_eq_impl((check_eq_t)S->F.Refs, 0, What, File, Line);
    check_eq_impl((check_eq_t)RdcuEhciFwdRef(&S->F), 0, What, File, Line);
}

static void test_door_fwd(void)
{
    FWDSIM s;
    int took;

    /* the start */
    SimInit(&s);
    CHECK_EQ(s.F.State, RDCU_EHCI_FWD_BUILDING, "Init: Building");
    CHECK_EQ(s.F.Refs, 3, "Init: three references");
    CHECK_EQ(s.F.Linked, 1, "Init: linked");
    CHECK_EQ(s.F.Routine, 1, "Init: the outer cancel routine set");
    CHECK_EQ(s.F.CancelPending, 0, "Init: no cancel asked");
    RdcuEhciFwdSubmitting(&s.F);
    CHECK_EQ(s.F.State, RDCU_EHCI_FWD_SUBMITTING, "Submitting");

    /* the plain order: submitted, then the inner completion */
    SimInit(&s);
    RdcuEhciFwdSubmitting(&s.F);
    CHECK_EQ(RdcuEhciFwdSubmitDone(&s.F), RDCU_EHCI_FWDC_NONE, "plain: nothing to cancel");
    CHECK_EQ(s.F.State, RDCU_EHCI_FWD_SUBMITTED, "plain: Submitted");
    SimDrop(&s);                                /* the submitter's */
    took = RdcuEhciFwdInnerDone(&s.F);
    CHECK_EQ(took, 1, "plain: the completion takes the outer request");
    CHECK_EQ(s.F.State, RDCU_EHCI_FWD_COMPLETED, "plain: Completed");
    SimOwner(&s, took);
    SimDrop(&s);                                /* the inner's */
    SIM_END(&s, "plain order");

    /* the inner completion before a cancel: the cleanup comes late */
    SimInit(&s);
    RdcuEhciFwdSubmitting(&s.F);
    RdcuEhciFwdSubmitDone(&s.F);
    SimDrop(&s);
    CHECK_EQ(RdcuEhciFwdRef(&s.F), 1, "completion first: the cleanup's walk holds it");
    took = RdcuEhciFwdInnerDone(&s.F);
    SimOwner(&s, took);
    SimDrop(&s);
    CHECK_EQ(RdcuEhciFwdTakeOuter(&s.F), 0, "completion first: the cleanup finds the outer request taken");
    CHECK_EQ(RdcuEhciFwdAskCancel(&s.F), RDCU_EHCI_FWDC_NONE, "completion first: nothing to cancel");
    CHECK_EQ(s.Freed, 0, "completion first: the walker's reference keeps it");
    SimDrop(&s);
    SIM_END(&s, "completion before the cancel");

    /* the inner completion after a cancel: the outer cancel routine runs in
       Submitted */
    SimInit(&s);
    RdcuEhciFwdSubmitting(&s.F);
    RdcuEhciFwdSubmitDone(&s.F);
    SimDrop(&s);
    RdcuEhciFwdCancelRoutine(&s.F);
    SimTake(&s, 1);
    CHECK_EQ(RdcuEhciFwdAskCancel(&s.F), RDCU_EHCI_FWDC_NOW, "cancel in Submitted: IoCancelIrp now");
    SimDrop(&s);                                /* the owner's, the cancel routine */
    took = RdcuEhciFwdInnerDone(&s.F);
    CHECK_EQ(took, 0, "cancel first: the completion leaves the outer request");
    SimOwner(&s, took);
    SimDrop(&s);
    SIM_END(&s, "completion after the cancel");

    /* a cancel during Building */
    SimInit(&s);
    RdcuEhciFwdCancelRoutine(&s.F);
    SimTake(&s, 1);
    CHECK_EQ(RdcuEhciFwdAskCancel(&s.F), RDCU_EHCI_FWDC_DEFER, "cancel in Building: deferred");
    CHECK_EQ(s.F.CancelPending, 1, "Building: the flag set");
    CHECK_EQ(s.F.State, RDCU_EHCI_FWD_BUILDING, "Building: state kept");
    SimDrop(&s);
    RdcuEhciFwdSubmitting(&s.F);
    CHECK_EQ(RdcuEhciFwdSubmitDone(&s.F), RDCU_EHCI_FWDC_NOW, "Building's cancel: the submitter cancels");
    CHECK_EQ(s.F.CancelPending, 0, "the flag cleared");
    CHECK_EQ(s.F.State, RDCU_EHCI_FWD_SUBMITTED, "Submitted");
    SimDrop(&s);
    took = RdcuEhciFwdInnerDone(&s.F);
    CHECK_EQ(took, 0, "Building's cancel: the outer request the cancel routine's");
    SimOwner(&s, took);
    SimDrop(&s);
    SIM_END(&s, "cancel during Building");

    /* a cleanup during Submitting: it takes the outer request */
    SimInit(&s);
    RdcuEhciFwdSubmitting(&s.F);
    CHECK_EQ(RdcuEhciFwdRef(&s.F), 1, "Submitting: the cleanup's reference");
    took = RdcuEhciFwdTakeOuter(&s.F);
    CHECK_EQ(took, 1, "Submitting: the cleanup takes the outer request");
    SimOwner(&s, took);
    CHECK_EQ(RdcuEhciFwdAskCancel(&s.F), RDCU_EHCI_FWDC_DEFER, "cancel in Submitting: deferred");
    CHECK_EQ(s.F.CancelPending, 1, "Submitting: the flag set");
    SimDrop(&s);                                /* the cleanup's */
    CHECK_EQ(RdcuEhciFwdSubmitDone(&s.F), RDCU_EHCI_FWDC_NOW, "Submitting's cancel: the submitter cancels");
    CHECK_EQ(s.F.CancelPending, 0, "the flag cleared");
    CHECK_EQ(RdcuEhciFwdSubmitDone(&s.F), RDCU_EHCI_FWDC_NONE, "the cancel made once");
    SimDrop(&s);
    took = RdcuEhciFwdInnerDone(&s.F);
    SimOwner(&s, took);
    SimDrop(&s);
    SIM_END(&s, "cancel during Submitting");

    /* an inline completion during Submitting, no cancel */
    SimInit(&s);
    RdcuEhciFwdSubmitting(&s.F);
    took = RdcuEhciFwdInnerDone(&s.F);
    CHECK_EQ(took, 1, "inline: the completion takes the outer request");
    SimOwner(&s, took);
    SimDrop(&s);                                /* the inner's */
    CHECK_EQ(s.Freed, 0, "inline: the submitter's reference keeps it");
    CHECK_EQ(s.F.Linked, 1, "inline: still linked");
    CHECK_EQ(RdcuEhciFwdSubmitDone(&s.F), RDCU_EHCI_FWDC_NONE, "inline: nothing to cancel");
    CHECK_EQ(s.F.State, RDCU_EHCI_FWD_COMPLETED, "inline: Completed kept");
    SimDrop(&s);
    SIM_END(&s, "inline completion");

    /* an inline completion during Submitting after a cancel */
    SimInit(&s);
    RdcuEhciFwdSubmitting(&s.F);
    RdcuEhciFwdCancelRoutine(&s.F);
    SimTake(&s, 1);
    CHECK_EQ(RdcuEhciFwdAskCancel(&s.F), RDCU_EHCI_FWDC_DEFER, "inline after cancel: deferred");
    SimDrop(&s);
    took = RdcuEhciFwdInnerDone(&s.F);
    CHECK_EQ(took, 0, "inline after cancel: the cancel routine's");
    SimOwner(&s, took);
    SimDrop(&s);
    CHECK_EQ(s.Freed, 0, "inline after cancel: kept by the submitter");
    CHECK_EQ(RdcuEhciFwdSubmitDone(&s.F), RDCU_EHCI_FWDC_NONE, "inline after cancel: no IoCancelIrp on a completed request");
    CHECK_EQ(s.F.State, RDCU_EHCI_FWD_COMPLETED, "inline after cancel: Completed kept");
    SimDrop(&s);
    SIM_END(&s, "inline completion after a cancel");

    /* Building fails, the outer request still the submitter's */
    SimInit(&s);
    took = RdcuEhciFwdBuildFailed(&s.F);
    CHECK_EQ(took, 1, "build failed: the submitter takes the outer request");
    CHECK_EQ(s.F.State, RDCU_EHCI_FWD_COMPLETED, "build failed: Completed");
    SimDrop(&s);                                /* the inner's, unused */
    SimOwner(&s, took);
    SimDrop(&s);                                /* the submitter's, last */
    SIM_END(&s, "build failed");

    /* Building fails with a timeout pass's reference held across it */
    SimInit(&s);
    CHECK_EQ(RdcuEhciFwdRef(&s.F), 1, "build failed: the walker's reference");
    CHECK_EQ(RdcuEhciFwdAskCancel(&s.F), RDCU_EHCI_FWDC_DEFER, "build failed: the timeout defers");
    took = RdcuEhciFwdBuildFailed(&s.F);
    SimDrop(&s);
    SimOwner(&s, took);
    SimDrop(&s);
    CHECK_EQ(s.Freed, 0, "build failed: the walker still holds it");
    CHECK_EQ(s.F.Linked, 1, "build failed: still linked for the walker");
    SimDrop(&s);                                /* the walker's */
    SIM_END(&s, "build failed, walker across it");

    /* Building fails after the cancel routine took the outer request */
    SimInit(&s);
    RdcuEhciFwdCancelRoutine(&s.F);
    SimTake(&s, 1);
    RdcuEhciFwdAskCancel(&s.F);
    SimDrop(&s);                                /* the cancel routine's owner reference */
    took = RdcuEhciFwdBuildFailed(&s.F);
    CHECK_EQ(took, 0, "build failed after the cancel: not the submitter's");
    SimDrop(&s);
    SimOwner(&s, took);
    SimDrop(&s);
    SIM_END(&s, "build failed after the cancel routine");

    /* the same with a remove's reference held across it */
    SimInit(&s);
    CHECK_EQ(RdcuEhciFwdRef(&s.F), 1, "remove's reference");
    RdcuEhciFwdCancelRoutine(&s.F);
    SimTake(&s, 1);
    SimDrop(&s);
    took = RdcuEhciFwdBuildFailed(&s.F);
    CHECK_EQ(took, 0, "the remove finds it taken");
    SimDrop(&s);
    SimOwner(&s, took);
    SimDrop(&s);
    CHECK_EQ(RdcuEhciFwdTakeOuter(&s.F), 0, "the remove: nothing to take");
    CHECK_EQ(RdcuEhciFwdAskCancel(&s.F), RDCU_EHCI_FWDC_NONE, "the remove: completed");
    CHECK_EQ(s.Freed, 0, "the remove's reference keeps it");
    SimDrop(&s);
    SIM_END(&s, "build failed after the cancel routine, remove across it");

    /* the timeout before the completion */
    SimInit(&s);
    RdcuEhciFwdSubmitting(&s.F);
    RdcuEhciFwdSubmitDone(&s.F);
    SimDrop(&s);
    CHECK_EQ(RdcuEhciFwdRef(&s.F), 1, "timeout: its reference");
    CHECK_EQ(RdcuEhciFwdAskCancel(&s.F), RDCU_EHCI_FWDC_NOW, "timeout in Submitted: now");
    SimDrop(&s);
    took = RdcuEhciFwdInnerDone(&s.F);
    CHECK_EQ(took, 1, "timeout: the completion completes the outer request");
    SimOwner(&s, took);
    SimDrop(&s);
    SIM_END(&s, "timeout before completion");

    /* the timeout after the completion, before the inner drop */
    SimInit(&s);
    RdcuEhciFwdSubmitting(&s.F);
    RdcuEhciFwdSubmitDone(&s.F);
    SimDrop(&s);
    took = RdcuEhciFwdInnerDone(&s.F);
    SimOwner(&s, took);
    CHECK_EQ(RdcuEhciFwdRef(&s.F), 1, "late timeout: it finds the context");
    CHECK_EQ(RdcuEhciFwdAskCancel(&s.F), RDCU_EHCI_FWDC_NONE, "late timeout: nothing");
    SimDrop(&s);                                /* the inner's */
    CHECK_EQ(s.Freed, 0, "late timeout: kept by the walker");
    SimDrop(&s);
    SIM_END(&s, "timeout after completion");

    /* the timeout after the last drop: it finds nothing */
    SimInit(&s);
    RdcuEhciFwdSubmitting(&s.F);
    RdcuEhciFwdSubmitDone(&s.F);
    SimDrop(&s);
    took = RdcuEhciFwdInnerDone(&s.F);
    SimOwner(&s, took);
    SimDrop(&s);
    CHECK_EQ(RdcuEhciFwdRef(&s.F), 0, "a walker after the last drop: not taken");
    CHECK_EQ(s.F.Refs, 0, "the count stays 0");
    CHECK_EQ(RdcuEhciFwdDrop(&s.F), 0, "a drop with no reference ignored");
    CHECK_EQ(s.F.Refs, 0, "and the count not wrapped");
    SIM_END(&s, "walker after the last drop");

    /* the cleanup then the remove, in Submitted */
    SimInit(&s);
    RdcuEhciFwdSubmitting(&s.F);
    RdcuEhciFwdSubmitDone(&s.F);
    SimDrop(&s);
    CHECK_EQ(RdcuEhciFwdRef(&s.F), 1, "cleanup's reference");
    took = RdcuEhciFwdTakeOuter(&s.F);
    CHECK_EQ(took, 1, "the cleanup takes the outer request once");
    SimOwner(&s, took);
    CHECK_EQ(RdcuEhciFwdAskCancel(&s.F), RDCU_EHCI_FWDC_NOW, "the cleanup cancels now");
    CHECK_EQ(RdcuEhciFwdRef(&s.F), 1, "remove's reference");
    took = RdcuEhciFwdTakeOuter(&s.F);
    CHECK_EQ(took, 0, "the remove finds it taken");
    SimOwner(&s, took);
    CHECK_EQ(RdcuEhciFwdAskCancel(&s.F), RDCU_EHCI_FWDC_NOW, "the remove cancels too");
    SimDrop(&s);
    SimDrop(&s);
    took = RdcuEhciFwdInnerDone(&s.F);
    CHECK_EQ(took, 0, "the completion leaves it");
    SimOwner(&s, took);
    SimDrop(&s);
    SIM_END(&s, "cleanup then remove");

    /* the device gone in Building, the cleanup after it */
    SimInit(&s);
    took = RdcuEhciFwdTakeOuter(&s.F);
    CHECK_EQ(took, 1, "device gone: takes the outer request");
    SimOwner(&s, took);
    CHECK_EQ(RdcuEhciFwdAskCancel(&s.F), RDCU_EHCI_FWDC_DEFER, "device gone in Building: deferred");
    CHECK_EQ(RdcuEhciFwdTakeOuter(&s.F), 0, "the cleanup after: nothing");
    CHECK_EQ(RdcuEhciFwdAskCancel(&s.F), RDCU_EHCI_FWDC_DEFER, "deferred again");
    RdcuEhciFwdSubmitting(&s.F);
    CHECK_EQ(RdcuEhciFwdSubmitDone(&s.F), RDCU_EHCI_FWDC_NOW, "one IoCancelIrp for both");
    SimDrop(&s);
    took = RdcuEhciFwdInnerDone(&s.F);
    SimOwner(&s, took);
    SimDrop(&s);
    SIM_END(&s, "device gone then cleanup");
}

/* The door count: closed before the first start, open from it, closed by
   the remove, which waits only while something is held; the cleanup's
   barrier at the link. */
static void test_door_gate(void)
{
    RDCU_EHCI_GATE g;

    RdcuEhciGateInit(&g);
    CHECK_EQ(g.Open, 0, "Init: closed");
    CHECK_EQ(g.Count, 0, "Init: nothing held");
    CHECK_EQ(RdcuEhciGateEnter(&g), RDCU_EHCI_ST_NOT_CONNECTED, "before the first start: refused");
    CHECK_EQ(g.Count, 0, "nothing taken");
    CHECK_EQ(RdcuEhciGateLink(&g, 0, 0), RDCU_EHCI_ST_NOT_CONNECTED, "before the first start: no link");
    RdcuEhciGateOpen(&g);
    CHECK_EQ(RdcuEhciGateEnter(&g), RDCU_EHCI_ST_SUCCESS, "open: admitted");
    CHECK_EQ(RdcuEhciGateEnter(&g), RDCU_EHCI_ST_SUCCESS, "open: a second");
    CHECK_EQ(g.Count, 2, "two held");
    CHECK_EQ(RdcuEhciGateLeave(&g), 0, "open: a leave tells nobody");
    CHECK_EQ(RdcuEhciGateLeave(&g), 0, "open: the last leave tells nobody either");
    CHECK_EQ(g.Count, 0, "none held");
    CHECK_EQ(RdcuEhciGateLeave(&g), 0, "a leave with nothing held ignored");
    CHECK_EQ(g.Count, 0, "the count not wrapped");
    /* a stop and a start again: still open */
    RdcuEhciGateOpen(&g);
    CHECK_EQ(g.Open, 1, "a start after a stop finds it open");

    /* the cleanup's barrier */
    CHECK_EQ(RdcuEhciGateLink(&g, 0, 0), RDCU_EHCI_ST_SUCCESS, "unmarked handle: linked");
    CHECK_EQ(RdcuEhciGateLink(&g, 0, 1), RDCU_EHCI_ST_CANCELLED, "marked handle: refused, nothing published");

    /* the remove with two held */
    RdcuEhciGateEnter(&g);
    RdcuEhciGateEnter(&g);
    CHECK_EQ(RdcuEhciGateClose(&g), 0, "remove with two held: it waits");
    CHECK_EQ(RdcuEhciGateEnter(&g), RDCU_EHCI_ST_NOT_CONNECTED, "closed: refused");
    CHECK_EQ(g.Count, 2, "nothing taken by the refusal");
    CHECK_EQ(RdcuEhciGateLink(&g, 0, 0), RDCU_EHCI_ST_NOT_CONNECTED, "closed: no link");
    CHECK_EQ(RdcuEhciGateLink(&g, 0, 1), RDCU_EHCI_ST_NOT_CONNECTED, "closed and marked: the closed door first");
    CHECK_EQ(RdcuEhciGateLeave(&g), 0, "one left");
    CHECK_EQ(RdcuEhciGateLeave(&g), 1, "the last leave sets the remove's event");
    CHECK_EQ(RdcuEhciGateLeave(&g), 0, "and only once");
    CHECK_EQ(RdcuEhciGateClose(&g), 1, "a second close finds nothing held");

    /* the remove with nothing held */
    RdcuEhciGateInit(&g);
    RdcuEhciGateOpen(&g);
    CHECK_EQ(RdcuEhciGateClose(&g), 1, "remove with nothing held: no wait");

    /* the receiving hub FDO's door: a dispatch admitted on both doors and
       delayed across the hub's close is refused at its link, so the hub's
       remove walk sees every context there will be */
    {
        RDCU_EHCI_GATE c;
        RDCU_EHCI_GATE h;

        RdcuEhciGateInit(&c);
        RdcuEhciGateOpen(&c);
        RdcuEhciGateInit(&h);
        RdcuEhciGateOpen(&h);
        CHECK_EQ(RdcuEhciGateEnter(&h), RDCU_EHCI_ST_SUCCESS, "hub: the dispatch counted");
        CHECK_EQ(RdcuEhciGateEnter(&c), RDCU_EHCI_ST_SUCCESS, "controller: the dispatch counted");
        CHECK_EQ(RdcuEhciGateLink(&c, &h, 0), RDCU_EHCI_ST_SUCCESS, "both open: linked");
        CHECK_EQ(RdcuEhciGateClose(&h), 0, "the hub's remove closes its door and waits");
        CHECK_EQ(RdcuEhciGateLink(&c, &h, 0), RDCU_EHCI_ST_NOT_CONNECTED, "delayed past the hub's close: refused");
        CHECK_EQ(RdcuEhciGateLink(&c, &h, 1), RDCU_EHCI_ST_NOT_CONNECTED, "and marked: the closed door first");
        CHECK_EQ(RdcuEhciGateLeave(&c), 0, "controller count back, its door open");
        CHECK_EQ(RdcuEhciGateLeave(&h), 1, "the hub's last leave sets its remove's event");
        RdcuEhciGateOpen(&h);
        CHECK_EQ(RdcuEhciGateLink(&c, &h, 0), RDCU_EHCI_ST_SUCCESS, "both open again");
        CHECK_EQ(RdcuEhciGateLink(&c, 0, 0), RDCU_EHCI_ST_SUCCESS, "no receiving door: the controller's alone");
    }
}

/* A forwarded request's context and its door count together: a dispatch
   that loses the race with the cleanup's mark, and the controller's remove
   with contexts in every state, each ending with the outer request
   completed once, each context freed once and the remove's event set
   once, after the last release. */
static void SimRelease(FWDSIM *S, RDCU_EHCI_GATE *G, int *Events)
{
    int before;

    before = S->Freed;
    SimDrop(S);
    if (S->Freed != before && RdcuEhciGateLeave(G)) {
        (*Events)++;
    }
}

static void test_door_remove(void)
{
    RDCU_EHCI_GATE g;
    FWDSIM s[4];
    int events;
    int took;
    int i;
    int marked;

    /* the cleanup marks while a dispatch is between its choice and its
       link: the dispatch is refused and frees its own unlinked context */
    RdcuEhciGateInit(&g);
    RdcuEhciGateOpen(&g);
    CHECK_EQ(RdcuEhciGateEnter(&g), RDCU_EHCI_ST_SUCCESS, "the dispatch counts");
    marked = 1;                                 /* the cleanup, under the lock */
    CHECK_EQ(RdcuEhciGateLink(&g, 0, marked), RDCU_EHCI_ST_CANCELLED, "the dispatch after the mark: refused");
    CHECK_EQ(RdcuEhciGateLeave(&g), 0, "the dispatch gives its count back");
    CHECK_EQ(g.Count, 0, "nothing held");
    /* and a dispatch that links first is found by the cleanup's walk */
    marked = 0;
    CHECK_EQ(RdcuEhciGateEnter(&g), RDCU_EHCI_ST_SUCCESS, "a second dispatch");
    CHECK_EQ(RdcuEhciGateLink(&g, 0, marked), RDCU_EHCI_ST_SUCCESS, "linked before the mark");
    SimInit(&s[0]);
    CHECK_EQ(RdcuEhciFwdRef(&s[0].F), 1, "the cleanup finds it on the list");
    took = RdcuEhciFwdTakeOuter(&s[0].F);
    CHECK_EQ(took, 1, "the cleanup takes the outer request");
    SimOwner(&s[0], took);
    CHECK_EQ(RdcuEhciFwdAskCancel(&s[0].F), RDCU_EHCI_FWDC_DEFER, "Building: deferred");
    events = 0;
    SimRelease(&s[0], &g, &events);             /* the cleanup's */
    RdcuEhciFwdSubmitting(&s[0].F);
    CHECK_EQ(RdcuEhciFwdSubmitDone(&s[0].F), RDCU_EHCI_FWDC_NOW, "the submitter cancels");
    SimRelease(&s[0], &g, &events);             /* the submitter's */
    took = RdcuEhciFwdInnerDone(&s[0].F);
    SimOwner(&s[0], took);
    SimRelease(&s[0], &g, &events);             /* the inner's */
    SIM_END(&s[0], "the cleanup's walk");
    CHECK_EQ(g.Count, 0, "its count given back at the last release");
    CHECK_EQ(events, 0, "the door open: no event");

    /* the controller's remove with contexts in Building, Submitting,
       Submitted and Completed (the inner reference not yet dropped) */
    RdcuEhciGateInit(&g);
    RdcuEhciGateOpen(&g);
    for (i = 0; i < 4; i++) {
        RdcuEhciGateEnter(&g);
        SimInit(&s[i]);
    }
    RdcuEhciFwdSubmitting(&s[1].F);
    RdcuEhciFwdSubmitting(&s[2].F);
    RdcuEhciFwdSubmitDone(&s[2].F);
    SimDrop(&s[2]);                             /* its submitter's */
    RdcuEhciFwdSubmitting(&s[3].F);
    RdcuEhciFwdSubmitDone(&s[3].F);
    SimDrop(&s[3]);
    took = RdcuEhciFwdInnerDone(&s[3].F);
    SimOwner(&s[3], took);
    events = 0;
    CHECK_EQ(RdcuEhciGateClose(&g), 0, "the remove closes the door and waits");
    CHECK_EQ(RdcuEhciGateEnter(&g), RDCU_EHCI_ST_NOT_CONNECTED, "a new request refused");
    for (i = 0; i < 4; i++) {
        CHECK_EQ(RdcuEhciFwdRef(&s[i].F), 1, "the remove holds each listed context");
        took = RdcuEhciFwdTakeOuter(&s[i].F);
        SimOwner(&s[i], took);
    }
    CHECK_EQ(RdcuEhciFwdAskCancel(&s[0].F), RDCU_EHCI_FWDC_DEFER, "remove: Building deferred");
    CHECK_EQ(RdcuEhciFwdAskCancel(&s[1].F), RDCU_EHCI_FWDC_DEFER, "remove: Submitting deferred");
    CHECK_EQ(RdcuEhciFwdAskCancel(&s[2].F), RDCU_EHCI_FWDC_NOW, "remove: Submitted cancelled now");
    CHECK_EQ(RdcuEhciFwdAskCancel(&s[3].F), RDCU_EHCI_FWDC_NONE, "remove: Completed left");
    for (i = 0; i < 4; i++) {
        SimRelease(&s[i], &g, &events);         /* the remove's references */
    }
    CHECK_EQ(events, 0, "the remove still waits");
    SimRelease(&s[3], &g, &events);             /* the late inner drop */
    CHECK_EQ(events, 0, "three still held");
    /* Building fails after the remove: nothing was handed to usbdi.c */
    took = RdcuEhciFwdBuildFailed(&s[0].F);
    CHECK_EQ(took, 0, "the remove took the outer request");
    SimRelease(&s[0], &g, &events);             /* the unused inner's */
    SimRelease(&s[0], &g, &events);             /* the submitter's */
    /* Submitting returns: the deferred cancel made */
    CHECK_EQ(RdcuEhciFwdSubmitDone(&s[1].F), RDCU_EHCI_FWDC_NOW, "the submitter makes the remove's cancel");
    SimRelease(&s[1], &g, &events);
    took = RdcuEhciFwdInnerDone(&s[1].F);
    SimOwner(&s[1], took);
    CHECK_EQ(events, 0, "two still held");
    SimRelease(&s[1], &g, &events);
    took = RdcuEhciFwdInnerDone(&s[2].F);
    SimOwner(&s[2], took);
    CHECK_EQ(events, 0, "one still held");
    SimRelease(&s[2], &g, &events);
    CHECK_EQ(events, 1, "the last release sets the event once");
    CHECK_EQ(g.Count, 0, "drained");
    for (i = 0; i < 4; i++) {
        SIM_END(&s[i], "the controller's remove");
    }
}

/* A file's bytes with every space, tab, CR and LF taken out, NUL-ended, so
   that the patterns below do not depend on how a line is broken; NULL when
   it cannot be read. */
static char *slurp_squeezed(const char *path)
{
    FILE *f = fopen(path, "rb");
    char *b;
    int c;
    size_t n = 0;
    size_t cap = 1u << 16;

    if (f == NULL) {
        return NULL;
    }
    b = (char *)malloc(cap);
    while (b != NULL && (c = fgetc(f)) != EOF) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            continue;
        }
        if (n + 1 >= cap) {
            char *nb = (char *)realloc(b, cap * 2);

            if (nb == NULL) {
                free(b);
                b = NULL;
                break;
            }
            b = nb;
            cap *= 2;
        }
        b[n++] = (char)c;
    }
    if (b != NULL) {
        b[n] = '\0';
    }
    fclose(f);
    return b;
}

static void test_core43_host_wiring(void)
{
    char *own = slurp_squeezed("../msbv/rdcumsbo.c");
    char *wdm = slurp_squeezed("../wdm/rdcu_hcd_ctl.c");
    char *ehci = slurp_squeezed("../ehci/rdcu_ehci_pnp.c");
    char *usbdi = slurp_squeezed("../ehci/usbdi.c");
    char *adapter = slurp_squeezed("../msbv/adapt/rdcuclad.c");

    CHECK(own != NULL &&
          strstr(own, "#ifRDCU_CONTRACT_MINOR>=43UL"
                      "start.Caps=RDCU_CAP_DMA_ZEROED;"
                      "#elsestart.Caps=0;#endif") != NULL &&
          strstr(own, "RDCU_CAP_SEGMENT_BOUNDED") == NULL,
          "Own grants zeroed DMA starting at contract 0.43 and takes the stall window");
    CHECK(wdm != NULL &&
          strstr(wdm, "start.Caps=RDCU_CAP_WORK_THREAD|RDCU_CAP_PASS_AT_ONCE|"
                      "RDCU_CAP_SELECTS_CONFIG;") != NULL &&
          strstr(wdm, "RDCU_CAP_DMA_ZEROED") == NULL &&
          strstr(wdm, "RDCU_CAP_SEGMENT_BOUNDED") == NULL,
          "xHCI WDM leaves the zeroed DMA and bounded segment grants clear");
    CHECK(ehci != NULL &&
          strstr(ehci, "start.Caps=RDCU_CAP_WORK_THREAD|RDCU_CAP_INTX_OWNED;") != NULL &&
          strstr(ehci, "RDCU_CAP_DMA_ZEROED") == NULL &&
          strstr(ehci, "RDCU_CAP_SEGMENT_BOUNDED") == NULL,
          "EHCI WDM leaves the zeroed DMA and bounded segment grants clear");
    CHECK(ehci != NULL && strstr(ehci, "r==RDCU_E_GONE||r==RDCU_E_CANCELLED||h->DmaKept") != NULL,
          "EHCI WDM does not retry an abandoned line start by polling");
    CHECK(usbdi != NULL &&
          strstr(usbdi, "if(P?P->Active!=0:") != NULL &&
          strstr(usbdi, "r->Pipe->Active++;r->OnWire=1;") != NULL,
          "EHCI WDM holds each bulk or interrupt pipe until its active submission ends");
    CHECK(adapter != NULL &&
          strstr(adapter, "own=(BOOLEAN)(p->Type==AD_EP_ISO||p->Owner==NULL);") != NULL &&
          strstr(adapter, "if(!own){returnRDCUCL_OK;}r=AdPart(p,s);") != NULL &&
          strstr(adapter, "if(p->Owner!=NULL||p->QHead==NULL){AdUnlock(p->Host,t);return;}") != NULL,
          "Own submits and promotes bulk or interrupt transfers only without an active owner");
    free(adapter);
    free(usbdi);
    free(ehci);
    free(wdm);
    free(own);
}

/* Hold both production callers to the shared pacing decision. */
static void test_quiet_pace_wiring(void)
{
    char *pnp = slurp_squeezed("../ehci/rdcu_ehci_pnp.c");

    CHECK(pnp != NULL, "quiet pacing source read");
    if (pnp != NULL) {
        CHECK(strstr(pnp, "if(QuietDeferral!=0){ULONGperiod;"
                     "VmmInitState=RdcuEhciOsInitState();"
                     "period=RdcuEhciQuietPace(RdcuEhciTakeOverWait(1,VmmInitState,0),WORKER_PERIOD_MS);"
                     "if(period!=WORKER_PERIOD_MS){QuietWorkerWait(period);if(Stopping){break;}continue;}"
                     "(void)InterlockedExchange((PLONG)&QuietDeferral,0);}") != NULL,
              "WorkerThread uses the quiet pacing helper before entering the gate");
        CHECK(strstr(pnp, "staticvoidPollTimerArm(BOOLEANWaits){LARGE_INTEGERdue;"
                     "due.QuadPart=-(LONGLONG)(RdcuEhciQuietPace(QuietDeferral!=0&&!Waits,POLL_PERIOD_MS)*10000UL);"
                     "(void)KeSetTimer(&PollTimer,due,&PollTimerDpc);}") != NULL,
              "PollTimerArm uses the quiet pacing helper and published flag, but not while a thread waits");
        CHECK(strstr(pnp, "QuietDeferral=(side==RDCU_EHCI_PLAT_VMM)?1:0;") != NULL,
              "DriverEntry enables quiet deferral only on VMM");
        CHECK(strstr(pnp, "wait=(BOOLEAN)RdcuEhciTakeOverWait(RdcuPlatIsVmm(),initState,"
                     "RDCU_EHCI_TAKE_OVER_HOLD(Ext));if(wait){") != NULL,
              "FdoStart gates take-over on the VMM boundary and hold");
        CHECK(strstr(pnp, "if(RdcuEhciTakeOverWait(1,state,RDCU_EHCI_TAKE_OVER_HOLD(ext))){continue;}") != NULL,
              "TakeOverStarts gates pending starts on the VMM boundary and hold");
        CHECK(strstr(pnp, "initState=VmmInitState;wait=") != NULL,
              "FdoStart reads the published VMM state");
        CHECK(strstr(pnp, "state=VmmInitState;if(RdcuEhciTakeOverWait(") != NULL,
              "TakeOverStarts reads the published VMM state");
    }
    free(pnp);
}

/* Tie observation and notice consumption to the poll and worker boundaries. */
static void test_irq_watch_order(void)
{
    char *pnp = slurp_squeezed("../ehci/rdcu_ehci_pnp.c");

    CHECK(pnp != NULL, "interrupt watchdog source read");
    if (pnp != NULL) {
        CHECK(strstr(pnp, "h->Fdo=Fdo;h->Number=") != NULL &&
              strstr(pnp, "Fdo->Host=h;") != NULL &&
              strstr(pnp, "continue;}PowerAtStart(ext);RootHubCreate(ext);") != NULL,
              "deferred take-over uses the same reciprocal host link");
        CHECK(strstr(pnp, "if(start.IrqMode==RDCU_IRQ_LINE){IntBaseline(Fdo);") != NULL,
              "take a snapshot baseline on successful line start");
        CHECK(strstr(pnp, "if(passive&&!ext->IntRestoreOwed&&IntLineActive(ext)){IntObserve(ext,RdcuSvcClockMs());}") != NULL,
              "passive wait polls sample active lines with no restore owed");
        CHECK(strstr(pnp, "Fdo->IntPowerBusy=TRUE;r=RdcuCtlSuspend(h->Ctl);Fdo->IntPowerBusy=FALSE;") != NULL &&
              strstr(pnp, "Fdo->IntPowerBusy=TRUE;r=RdcuCtlResume(h->Ctl);Fdo->IntPowerBusy=FALSE;") != NULL &&
              strstr(pnp, "Ext->Suspended||Ext->IntPowerBusy||") != NULL,
              "power entries can stop the core without a nested watchdog snapshot");
        CHECK(strstr(pnp, "RdcuEhciPollAll();(void)IntWatchAll();WorkAll();") != NULL &&
              strstr(pnp, "live=IntWatchAll();CoreLeave();") != NULL,
              "observe before work and consume core notices before releasing the gate");
        CHECK(strstr(pnp, "if(live||(wait!=STATUS_SUCCESS&&wait!=STATUS_TIMEOUT)){"
                     "(void)KeDelayExecutionThread(KernelMode,FALSE,&t);}") != NULL,
              "a live pass yields its slice even with a signalled event");
    }
    free(pnp);
}

/* Verify the unsupported-suspend plan reaches the runtime-tested line drop. */
static void test_irq_power_order(void)
{
    char *pnp = slurp_squeezed("../ehci/rdcu_ehci_pnp.c");

    CHECK(pnp != NULL, "interrupt power source read");
    if (pnp != NULL) {
        CHECK(strstr(pnp, "r=RdcuCtlSuspend(h->Ctl);Fdo->IntPowerBusy=FALSE;"
                     "if(r==RDCU_E_NOT_SUPPLIED){"
                     "returnRDCU_EHCI_R_NOT_SUPPLIED;}") != NULL,
              "unsupported suspend selects the line drop plan");
        CHECK(strstr(pnp, "caseRDCU_EHCI_STEP_DROP_LINE:IntDropForDx(Ext);break;") != NULL,
              "suspend plan drops the line for unsupported suspend");
    }
    free(pnp);
}

/* The door's names follow the system DriverEntry read once (record 0020,
   section 3; record 0015, section 8): rdcu_ehci_door.c asks the kernel
   nothing itself, which scripts/platform/wdm-version.allow forbids adding
   for convenience, and takes DriverEntry's OnNt, set before the door's
   initialisation. Read from the sources as they stand. */
static void test_door_init_platform(void)
{
    char *door = slurp_squeezed("../ehci/rdcu_ehci_door.c");
    char *pnp = slurp_squeezed("../ehci/rdcu_ehci_pnp.c");

    CHECK(door != NULL && pnp != NULL, "rdcu_ehci_door.c and rdcu_ehci_pnp.c read");
    if (door != NULL && pnp != NULL) {
        const char *init = strstr(door, "voidRdcuEhciDoorInit(BOOLEANOnNt){");
        const char *de = strstr(pnp, "NTSTATUSNTAPIDriverEntry(");
        const char *set = de != NULL ? strstr(de, "OnNt=(side==RDCU_EHCI_PLAT_NT)?TRUE:FALSE;") : NULL;
        const char *call = de != NULL ? strstr(de, "RdcuEhciDoorInit(OnNt);") : NULL;

        CHECK(strstr(door, "IoIsWdmVersionAvailable") == NULL,
              "the door asks the kernel's version nothing itself");
        CHECK(init != NULL && strstr(init, "DoorNt=OnNt?1UL:0UL;") != NULL,
              "the door's system from its argument");
        CHECK(set != NULL && call != NULL && set < call,
              "DriverEntry passes OnNt, read before the door's initialisation");
    }
    free(door);
    free(pnp);
}

/* Design record 0025, section 9.3 (stage 4): which kernel, by the
   platform answer. RdcuEhciPlatSide for each pair of answers, and, read
   from the sources as they stand, DriverEntry's order (the facts read
   first, the side taken from them, the load refused on REFUSE before
   OnNt is set) and no use of the WDM version left in the image's own
   files (question 1335). */
static void test_plat_side(void)
{
    char *pnp = slurp_squeezed("../ehci/rdcu_ehci_pnp.c");
    char *usbdi = slurp_squeezed("../ehci/usbdi.c");
    char *door = slurp_squeezed("../ehci/rdcu_ehci_door.c");

    CHECK_EQ(RdcuEhciPlatSide(0, 1), RDCU_EHCI_PLAT_NT, "NT sure: NT");
    CHECK_EQ(RdcuEhciPlatSide(1, 0), RDCU_EHCI_PLAT_VMM, "VMM sure: VMM");
    CHECK_EQ(RdcuEhciPlatSide(0, 0), RDCU_EHCI_PLAT_REFUSE, "unsure: refused");
    CHECK_EQ(RdcuEhciPlatSide(1, 1), RDCU_EHCI_PLAT_REFUSE, "both, which rdcuplat.c never answers: refused");
    CHECK(RDCU_EHCI_PLAT_REFUSE != RDCU_EHCI_PLAT_NT && RDCU_EHCI_PLAT_REFUSE != RDCU_EHCI_PLAT_VMM &&
              RDCU_EHCI_PLAT_NT != RDCU_EHCI_PLAT_VMM,
          "three distinct sides");

    CHECK(pnp != NULL && usbdi != NULL && door != NULL, "rdcu_ehci_pnp.c, usbdi.c and rdcu_ehci_door.c read");
    if (pnp != NULL && usbdi != NULL && door != NULL) {
        const char *de = strstr(pnp, "NTSTATUSNTAPIDriverEntry(PDRIVER_OBJECTDriver,PUNICODE_STRINGRegistryPath){");
        const char *facts = de != NULL ? strstr(de, "RDCU_PLAT_INIT_PATH(RegistryPath);") : NULL;
        const char *side = de != NULL ? strstr(de, "side=RdcuEhciPlatSide(RdcuPlatIsVmm(),RdcuPlatIsNt());") : NULL;
        const char *refuse = de != NULL ? strstr(de, "if(side==RDCU_EHCI_PLAT_REFUSE){") : NULL;
        const char *unsucc = refuse != NULL ? strstr(refuse, "returnSTATUS_UNSUCCESSFUL;}") : NULL;
        const char *set = de != NULL ? strstr(de, "OnNt=(side==RDCU_EHCI_PLAT_NT)?TRUE:FALSE;") : NULL;
        const char *drv = de != NULL ? strstr(de, "RdcuEhciDriver=Driver;") : NULL;
        const char *os = de != NULL ? strstr(de, "if(!RdcuEhciOsInit()){returnSTATUS_UNSUCCESSFUL;}") : NULL;

        CHECK(facts != NULL && drv != NULL && os != NULL && facts < drv && facts < os,
              "DriverEntry reads the facts first, with its registry path");
        CHECK(facts != NULL && side != NULL && facts < side, "the facts read before the side is taken");
        CHECK(side != NULL && refuse != NULL && side < refuse, "the side tested for REFUSE");
        CHECK(refuse != NULL && unsucc != NULL && set != NULL && unsucc < set,
              "REFUSE returns STATUS_UNSUCCESSFUL before OnNt is set");
        CHECK(strstr(pnp, "IoIsWdmVersionAvailable") == NULL, "rdcu_ehci_pnp.c asks no WDM version");
        CHECK(strstr(usbdi, "IoIsWdmVersionAvailable") == NULL, "usbdi.c asks no WDM version");
        CHECK(strstr(usbdi, "XhciFuncGhostStart(RdcuPlatIsNt()?1UL:0UL,") != NULL,
              "usbdi.c's ghost start told NT by the platform answer");
        CHECK(strstr(pnp, "ext->SurpriseReceived,OnNt)") != NULL,
              "the root hub's drop told NT by DriverEntry's OnNt");
        CHECK(strstr(door, "IoIsWdmVersionAvailable") == NULL, "the door asks no WDM version");
    }
    free(pnp);
    free(usbdi);
    free(door);
}

/* The host of the host contract (rdc-usb-core design record 0056, step 9;
   rdcu_ehci_pure.h): the clock's resolution, the start's table of
   settings, RdcUsbDisableControllers by type, the strings made ASCII and
   their language as the interim seam's core made them, the speeds and the
   statuses as the seam's. */
static void test_contract_host(void)
{
    RDCU_CLOCK c;
    RDCU_EHCI_U32 values[RDCU_EHCI_SETTING_COUNT];
    RDCU_EHCI_U8 present[RDCU_EHCI_SETTING_COUNT];
    RDCU_EHCI_U32 out[RDCU_EHCI_SET_COUNT];
    RDCU_EHCI_U8 st[RDCU_EHCI_SET_COUNT];
    char text[48];
    int i;
    static const RDCU_EHCI_U8 str[] = { 18, 3, ' ', 0, 'A', 0, 0x22, 0x21, 0x14, 0x20, 0x19, 0x20,
                                        0xE9, 0, 0x00, 0x30, ' ', 0 };
    static const RDCU_EHCI_U8 nul[] = { 12, 3, 'a', 0, 'b', 0, 0, 0, 'c', 0, 'd', 0 };
    static const RDCU_EHCI_U8 tab[] = { 10, 3, 9, 0, ' ', 0, 'x', 0, 'y', 0 };
    static const RDCU_EHCI_U8 langs[] = { 8, 3, 0x07, 0x04, 0x09, 0x04, 0x0C, 0x04 };
    static const RDCU_EHCI_U8 lang1[] = { 6, 3, 0x07, 0x04, 0x0C, 0x04 };
    static const RDCU_EHCI_U8 longer[] = { 6, 3, 'p', 0, 'q', 0, 'r', 0, 's', 0 };

    /* the resolution: a tick rounded up to whole milliseconds */
    RdcuClockInit(&c, 0, 100144UL);
    CHECK_EQ(RdcuClockStep(&c), 11UL, "NT's 10.0144 ms tick: 11 ms");
    RdcuClockInit(&c, 0, 156250UL);
    CHECK_EQ(RdcuClockStep(&c), 16UL, "15.625 ms: 16 ms");
    RdcuClockInit(&c, 0, 10000UL);
    CHECK_EQ(RdcuClockStep(&c), 1UL, "1 ms: 1 ms");
    RdcuClockInit(&c, 0, 0);
    CHECK_EQ(RdcuClockStep(&c), 10UL, "no increment, taken as 10 ms: 10 ms");

    /* the start's table: nothing read, every entry its seam default */
    for (i = 0; i < RDCU_EHCI_SETTING_COUNT; i++) {
        values[i] = 0xA5A5A5A5UL;
        present[i] = 0;
    }
    RdcuEhciStartSettings(values, present, RDCU_EHCI_SMBUS_UNKNOWN, out, st);
    CHECK_EQ(out[RDCU_EHCI_SET_XHCI_TIMEOUT], 5000UL, "the xHCI command timeout: 5,000 ms");
    CHECK_EQ(out[RDCU_EHCI_SET_OHCI_OUT], 0UL, "RdcUsbOhciOutPackets: 0");
    CHECK_EQ(out[RDCU_EHCI_SET_DEBUG], 3UL, "the level absent: level 1, UsbDebugLevel 3");
    CHECK_EQ(out[RDCU_EHCI_SET_MTT], 0UL, "RdcUsbHubMultiTt: 0");
    CHECK_EQ(out[RDCU_EHCI_SET_USB3], 1UL, "RdcUsbUsb3Hubs: 1");
    CHECK_EQ(out[RDCU_EHCI_SET_VENDOR], 1UL, "RdcUsbVendorConfig: 1");
    CHECK_EQ(out[RDCU_EHCI_SET_SMBUS], 0xFFFFFFFFUL, "RdcUsbAmdSmbusRev unknown: all ones");
    CHECK_EQ(out[RDCU_EHCI_SET_MAX_BUS], 255UL, "RdcUsbMaxPciBus: 255");
    CHECK_EQ(out[RDCU_EHCI_SET_ISO_BEFORE_INTERRUPT], 1UL, "RdcUsbIsoBeforeInterrupt: 1");
    for (i = 0; i < RDCU_EHCI_SET_COUNT; i++) {
        if (i != RDCU_EHCI_SET_DEBUG) {
            CHECK_EQ(st[i], RDCU_EHCI_SET_ABSENT, "nothing read: every other entry absent");
        }
    }
    CHECK_EQ(st[RDCU_EHCI_SET_DEBUG], RDCU_EHCI_SET_FOUND, "the level found as its default");
    /* each row read lands in its own entry, the others left */
    for (i = 0; i < RDCU_EHCI_SETTING_COUNT; i++) {
        present[i] = 1;
        values[i] = 100UL + (RDCU_EHCI_U32)i;
    }
    out[RDCU_EHCI_SET_ISO_QUEUE_MS] = 0xA5A5A5A5UL;
    st[RDCU_EHCI_SET_ISO_QUEUE_MS] = RDCU_EHCI_SET_FOUND;
    RdcuEhciStartSettings(values, present, 0x13UL, out, st);
    CHECK_EQ(RDCU_EHCI_SET_COUNT, 13, "thirteen contract settings");
    CHECK_EQ(RDCU_EHCI_SET_VERSION, 7, "contract table version");
    CHECK_EQ(RDCU_EHCI_SET_ISO_QUEUE_MS, 9, "isochronous queue row index");
    CHECK_EQ(out[RDCU_EHCI_SET_ISO_QUEUE_MS], 0, "isochronous queue default");
    CHECK_EQ(st[RDCU_EHCI_SET_ISO_QUEUE_MS], RDCU_EHCI_SET_ABSENT, "isochronous queue absent");
    CHECK_EQ(out[RDCU_EHCI_SET_DEBUG], 4UL, "RdcUsbLogVerbosity 100: level 2, UsbDebugLevel 4");
    CHECK_EQ(out[RDCU_EHCI_SET_VENDOR], 100UL + test_setting_row("RdcUsbVendorConfig"), "RdcUsbVendorConfig's row");
    CHECK_EQ(out[RDCU_EHCI_SET_USB3], 100UL + test_setting_row("RdcUsbUsb3Hubs"), "RdcUsbUsb3Hubs's row");
    CHECK_EQ(out[RDCU_EHCI_SET_MTT], 100UL + test_setting_row("RdcUsbHubMultiTt"), "RdcUsbHubMultiTt's row");
    CHECK_EQ(out[RDCU_EHCI_SET_OHCI_OUT], 100UL + test_setting_row("RdcUsbOhciOutPackets"),
             "RdcUsbOhciOutPackets's row");
    CHECK_EQ(out[RDCU_EHCI_SET_ISO_BEFORE_INTERRUPT], 100UL + test_setting_row("RdcUsbIsoBeforeInterrupt"),
             "RdcUsbIsoBeforeInterrupt's row");
    CHECK_EQ(st[RDCU_EHCI_SET_ISO_BEFORE_INTERRUPT], RDCU_EHCI_SET_FOUND, "its row read: found");
    CHECK_EQ(st[RDCU_EHCI_SET_DEBUG], RDCU_EHCI_SET_FOUND, "a row read: found");
    CHECK_EQ(st[RDCU_EHCI_SET_OHCI_OUT], RDCU_EHCI_SET_FOUND, "the OHCI row read: found");
    CHECK_EQ(out[RDCU_EHCI_SET_XHCI_TIMEOUT], 5000UL, "no row: its default however much is read");
    CHECK_EQ(st[RDCU_EHCI_SET_XHCI_TIMEOUT], RDCU_EHCI_SET_ABSENT, "no row: absent");
    CHECK_EQ(out[RDCU_EHCI_SET_MAX_BUS], 255UL, "RdcUsbMaxPciBus: no row");
    CHECK_EQ(out[RDCU_EHCI_SET_EXTENDED_TBC], 0, "ETE unused by companions");
    CHECK_EQ(st[RDCU_EHCI_SET_EXTENDED_TBC], RDCU_EHCI_SET_ABSENT, "ETE absent");
    /* 1 is the listed uPD controllers only (0 off, 2 every controller). */
    CHECK_EQ(out[RDCU_EHCI_SET_PACKET_ALIGN], 1, "PacketAlign default");
    CHECK_EQ(st[RDCU_EHCI_SET_PACKET_ALIGN], RDCU_EHCI_SET_ABSENT, "PacketAlign absent");
    CHECK_EQ(out[RDCU_EHCI_SET_DOORBELL_READBACK], 1, "DoorbellReadback default");
    CHECK_EQ(st[RDCU_EHCI_SET_DOORBELL_READBACK], RDCU_EHCI_SET_ABSENT, "DoorbellReadback absent");
    CHECK_EQ(out[RDCU_EHCI_SET_SMBUS], 0x13UL, "the SMBus answer given");
    CHECK_EQ(st[RDCU_EHCI_SET_SMBUS], RDCU_EHCI_SET_FOUND, "an answer: found");
    RdcuEhciStartSettings(values, present, 0xFFUL, out, st);
    CHECK_EQ(out[RDCU_EHCI_SET_SMBUS], 0xFFUL, "FFh is an answer");
    CHECK_EQ(st[RDCU_EHCI_SET_SMBUS], RDCU_EHCI_SET_FOUND, "FFh: found");
    RdcuEhciStartSettings(values, present, 0x100UL, out, st);
    CHECK_EQ(out[RDCU_EHCI_SET_SMBUS], 0xFFFFFFFFUL, "above FFh is none: the default");
    CHECK_EQ(st[RDCU_EHCI_SET_SMBUS], RDCU_EHCI_SET_ABSENT, "above FFh: absent");

    /* RdcUsbDisableControllers by type */
    CHECK_EQ(RdcuEhciTypeDisabled(RDCU_EHCI_HC_UHCI, 1), 1, "1 leaves a UHCI");
    CHECK_EQ(RdcuEhciTypeDisabled(RDCU_EHCI_HC_OHCI, 1), 0, "1 not an OHCI");
    CHECK_EQ(RdcuEhciTypeDisabled(RDCU_EHCI_HC_OHCI, 2), 1, "2 leaves an OHCI");
    CHECK_EQ(RdcuEhciTypeDisabled(RDCU_EHCI_HC_EHCI, 2), 0, "2 not an EHCI");
    CHECK_EQ(RdcuEhciTypeDisabled(RDCU_EHCI_HC_EHCI, 4), 1, "4 leaves an EHCI");
    CHECK_EQ(RdcuEhciTypeDisabled(RDCU_EHCI_HC_UHCI, 4), 0, "4 not a UHCI");
    CHECK_EQ(RdcuEhciTypeDisabled(RDCU_EHCI_HC_EHCI, 8), 0, "8 is xHCI's: no EHCI left");
    CHECK_EQ(RdcuEhciTypeDisabled(RDCU_EHCI_HC_EHCI, 0), 0, "0: none left");
    CHECK_EQ(RdcuEhciTypeDisabled(RDCU_EHCI_HC_OHCI, 15), 1, "all bits: left");
    CHECK_EQ(RdcuEhciTypeDisabled(RDCU_EHCI_HC_NONE, 15), 0, "no type: never");

    /* strings as the seam's core made them */
    CHECK_EQ(RdcuEhciStringAscii(str, sizeof(str), text, sizeof(text)), 1, "a string descriptor");
    CHECK_EQ(strcmp(text, "A\x99-'\xE9?"), 0, "blank skipped, TM, dash, quote, Latin-1, U+3000 as ?, trailing blank");
    CHECK_EQ(RdcuEhciStringAscii(nul, sizeof(nul), text, sizeof(text)), 1, "padded with 0");
    CHECK_EQ(strcmp(text, "ab"), 0, "ends at the first 0");
    CHECK_EQ(RdcuEhciStringAscii(tab, sizeof(tab), text, sizeof(text)), 1, "leading tab and blank");
    CHECK_EQ(strcmp(text, "xy"), 0, "leading blanks skipped");
    CHECK_EQ(RdcuEhciStringAscii(longer, sizeof(longer), text, sizeof(text)), 1, "bLength shorter than the read");
    CHECK_EQ(strcmp(text, "pq"), 0, "none past bLength");
    CHECK_EQ(RdcuEhciStringAscii(longer, 5, text, sizeof(text)), 1, "the read shorter than bLength");
    CHECK_EQ(strcmp(text, "p"), 0, "none past the read");
    CHECK_EQ(RdcuEhciStringAscii(longer, sizeof(longer), text, 2), 1, "room for one");
    CHECK_EQ(strcmp(text, "p"), 0, "at most Size - 1 characters");
    CHECK_EQ(RdcuEhciStringAscii(str, 3, text, sizeof(text)), 0, "3 bytes: none");
    CHECK_EQ(text[0], 0, "none: empty");
    CHECK_EQ(RdcuEhciStringAscii(langs, sizeof(langs), text, sizeof(text)), 1, "string 0 is a string too");
    CHECK_EQ(RdcuEhciStringAscii(NULL, 10, text, sizeof(text)), 0, "no descriptor");
    {
        RDCU_EHCI_U8 notstr[6];

        memcpy(notstr, lang1, sizeof(notstr));
        notstr[1] = 2;
        CHECK_EQ(RdcuEhciStringAscii(notstr, sizeof(notstr), text, sizeof(text)), 0, "another descriptor type");
        notstr[1] = 3;
        notstr[0] = 3;
        CHECK_EQ(RdcuEhciStringAscii(notstr, sizeof(notstr), text, sizeof(text)), 0, "bLength below 4");
    }

    /* the language */
    CHECK_EQ(RdcuEhciLangPick(langs, sizeof(langs), 1), 0x0409UL, "0409h listed second: 0409h");
    CHECK_EQ(RdcuEhciLangPick(lang1, sizeof(lang1), 1), 0x0407UL, "no 0409h: the first");
    CHECK_EQ(RdcuEhciLangPick(lang1, sizeof(lang1), 0), 0x0409UL, "not read: 0409h");
    CHECK_EQ(RdcuEhciLangPick(lang1, 3, 1), 0x0409UL, "shorter than 4: 0409h");
    CHECK_EQ(RdcuEhciLangPick(langs, 4, 1), 0x0407UL, "the read holds the first alone");

    /* speeds and statuses */
    CHECK_EQ(RdcuEhciSpeedSeam(0), RDCU_EHCI_SEAM_LOW, "low");
    CHECK_EQ(RdcuEhciSpeedSeam(1), RDCU_EHCI_SEAM_FULL, "full");
    CHECK_EQ(RdcuEhciSpeedSeam(2), RDCU_EHCI_SEAM_HIGH, "high");
    CHECK_EQ(RdcuEhciSpeedSeam(3), RDCU_EHCI_SEAM_SUPER, "super");
    CHECK_EQ(RdcuEhciSpeedSeam(4), RDCU_EHCI_SEAM_SUPER, "super plus as super");
    CHECK_EQ(RdcuEhciSpeedSeam(9), RDCU_EHCI_SEAM_FULL, "unknown as full");
    for (i = 0; i >= -9; i--) {
        CHECK_EQ(RdcuEhciSeamStatus(i, 0), i, "0 to -9 the same");
        CHECK_EQ(RdcuEhciSeamStatus(i, 1), i, "kept or not");
    }
    CHECK_EQ(RdcuEhciSeamStatus(-16, 0), RDCU_EHCI_R_LOST, "lost");
    CHECK_EQ(RdcuEhciSeamStatus(-13, 1), RDCU_EHCI_R_DMAKEPT, "failed, the memory kept");
    CHECK_EQ(RdcuEhciSeamStatus(-13, 0), RDCU_EHCI_R_IO, "failed, nothing kept");
    CHECK_EQ(RdcuEhciSeamStatus(-10, 0), RDCU_EHCI_R_BUSY, "refused: not running");
    CHECK_EQ(RdcuEhciSeamStatus(-11, 0), RDCU_EHCI_R_BUSY, "not supplied: not running");
    CHECK_EQ(RdcuEhciSeamStatus(-12, 1), RDCU_EHCI_R_IO, "short: an error");
    CHECK_EQ(RdcuEhciSeamStatus(-14, 0), RDCU_EHCI_R_IO, "no bandwidth: an error");
    CHECK_EQ(RdcuEhciSeamStatus(-15, 1), RDCU_EHCI_R_IO, "kept: an error");
    CHECK_EQ(RdcuEhciSeamStatus(1, 0), RDCU_EHCI_R_IO, "a positive value: an error");
}

/* The core's gate (design records 0023, section 3.2, and 0291) and the
   timer's poll (record 0023, section 6). The gate's operations one by one,
   then every state that three threads can reach, each entering and leaving
   again and again, beside the timer's DPC and the poll DPC that releases
   queue. Each gate operation is atomic, as under the gate's spin lock; a
   release is two steps, as in CoreRelease: the gate let go with the first
   waiter's wake set, then the poll DPC queued, with any other step between
   them. The poll DPC is one KDPC: a queue while it is queued is one
   queueing (KeInsertQueueDpc's FALSE), and a run dequeues it, so it may be
   queued and run again on another processor while a run is still in
   progress (two runs at most here). Each thread's wake is a synchronization
   event: a set stays until its wait takes it. At any time, any number of
   times: a wait ends early, a waiter gives up, the timer finds the first
   waiter late or not yet late (the gate held or free), another processor
   comes between that look and the poll it queues, the timer polls, a thread
   enters again. Lost is kept at one
   below its limit where it is lower, and each loss is taken both as the one
   that reaches the limit and as one that does not.

   In every state: at most one is inside; while the gate is free the first
   waiter is marked woken, and its wake is set or it is on its way; a woken waiter that comes to a free gate
   gets in. Where only those free moves are left, no thread waits, no DPC is
   queued or running, the gate is free with no mark, and a poll was made
   after every mark. */
#define GM_THREADS 3
#define GM_RUNS 2
/* a holder's steps: inside, then what is left of the release */
#define GM_INSIDE   1
#define GM_QUEUE    3
#define GM_WAIT     4
#define GM_DONE     5
typedef struct GateModel {
    RDCU_EHCI_CGATE G;
    RDCU_EHCI_CWAITER W[GM_THREADS];
    int Event[GM_THREADS];  /* the thread's wake, set */
    int Pc[GM_THREADS];     /* 0 to enter, GM_WAIT, GM_INSIDE and GM_QUEUE a holder's steps, GM_DONE */
    int Fl[GM_THREADS];     /* each release's answer */
    int Timer;              /* the timer's DPC: a holder's steps, or GM_DONE */
    int TFl;
    int Queued;             /* the poll DPC queued: one bit */
    int Run[GM_RUNS];       /* poll DPC runs in progress: 0 none, or a holder's steps */
    int RFl[GM_RUNS];
    int Owed;               /* a mark not yet followed by a successful try */
} GATE_MODEL;

#define GM_STATES 4000000UL
#define GM_HASH   (1UL << 23)
/* A state as it is stored: one byte for each part. */
#define GM_KEY    40
static unsigned char *gmStore;      /* the states seen, in order */
static unsigned long *gmTable;
static unsigned long gmCount, gmEnds, gmBad, gmStuck, gmTwoInside, gmShut, gmAsleep, gmFull;

static void GmPack(const GATE_MODEL *m, unsigned char *k)
{
    int i;

    memset(k, 0, GM_KEY);
    *k++ = (unsigned char)(m->G.Held | m->G.Missed << 1 | m->G.ByDpc << 2 | m->Queued << 3 | m->Owed << 4 | m->G.Refused << 5);
    *k++ = (unsigned char)(m->G.First == NULL ? 0 : m->G.First - m->W + 1);
    *k++ = (unsigned char)(m->G.Last == NULL ? 0 : m->G.Last - m->W + 1);
    *k++ = (unsigned char)m->G.Passes;
    *k++ = (unsigned char)m->G.Lost;
    *k++ = (unsigned char)m->Timer;
    *k++ = (unsigned char)m->TFl;
    for (i = 0; i < GM_THREADS; i++) {
        *k++ = (unsigned char)(m->W[i].Next == NULL ? 0 : m->W[i].Next - m->W + 1);
        *k++ = (unsigned char)(m->W[i].Queued | m->W[i].Woken << 1 | m->Event[i] << 2);
        *k++ = (unsigned char)m->Pc[i];
        *k++ = (unsigned char)m->Fl[i];
    }
    for (i = 0; i < GM_RUNS; i++) {
        *k++ = (unsigned char)m->Run[i];
        *k++ = (unsigned char)m->RFl[i];
    }
}

static void GmUnpack(const unsigned char *k, GATE_MODEL *m)
{
    int i;

    memset(m, 0, sizeof(*m));
    m->G.Held = *k & 1;
    m->G.Missed = *k >> 1 & 1;
    m->G.ByDpc = *k >> 2 & 1;
    m->Queued = *k >> 3 & 1;
    m->Owed = *k >> 4 & 1;
    m->G.Refused = *k++ >> 5 & 1;
    m->G.First = *k ? &m->W[*k - 1] : NULL;
    k++;
    m->G.Last = *k ? &m->W[*k - 1] : NULL;
    k++;
    m->G.Passes = *k++;
    m->G.Lost = *k++;
    m->Timer = *k++;
    m->TFl = *k++;
    for (i = 0; i < GM_THREADS; i++) {
        m->W[i].Next = *k ? &m->W[*k - 1] : NULL;
        k++;
        m->W[i].Queued = *k & 1;
        m->W[i].Woken = *k >> 1 & 1;
        m->Event[i] = *k++ >> 2 & 1;
        m->Pc[i] = *k++;
        m->Fl[i] = *k++;
    }
    for (i = 0; i < GM_RUNS; i++) {
        m->Run[i] = *k++;
        m->RFl[i] = *k++;
    }
}

static int GmInside(const GATE_MODEL *m)
{
    int n = 0;
    int i;

    for (i = 0; i < GM_THREADS; i++) {
        n += m->Pc[i] == GM_INSIDE;
    }
    for (i = 0; i < GM_RUNS; i++) {
        n += m->Run[i] == GM_INSIDE;
    }
    return n + (m->Timer == GM_INSIDE);
}

/* A state reached: checked and kept when it is new. */
static void GmKeep(const GATE_MODEL *m)
{
    unsigned char k[GM_KEY];
    unsigned long h = 2166136261UL;
    int i;

    GmPack(m, k);
    for (i = 0; i < GM_KEY; i++) {
        h = (h ^ k[i]) * 16777619UL;
    }
    h ^= h >> 15;
    for (h &= GM_HASH - 1; gmTable[h] != 0; h = (h + 1) & (GM_HASH - 1)) {
        if (memcmp(gmStore + (gmTable[h] - 1) * GM_KEY, k, GM_KEY) == 0) {
            return;
        }
    }
    if (gmCount == GM_STATES) {
        gmFull = 1;
        return;
    }
    memcpy(gmStore + gmCount * GM_KEY, k, GM_KEY);
    gmTable[h] = ++gmCount;
    gmTwoInside += GmInside(m) > 1;
    if (!m->G.Held && m->G.First != NULL) {
        i = (int)(m->G.First - m->W);
        gmAsleep += !m->G.First->Woken || !(m->Pc[i] == 0 || (m->Pc[i] == GM_WAIT && m->Event[i]));
    }
}

static void GmReach(GATE_MODEL *m)
{
    int i;

    if (m->G.Lost < RDCU_EHCI_CGATE_LOST - 1) {
        m->G.Lost = RDCU_EHCI_CGATE_LOST - 1;
    }
    for (i = 0; i < GM_THREADS; i++) {
        m->Fl[i] &= RDCU_EHCI_CGATE_QUEUE;      /* the wake is made already */
    }
    m->TFl &= RDCU_EHCI_CGATE_QUEUE;
    m->RFl[0] &= RDCU_EHCI_CGATE_QUEUE;
    m->RFl[1] &= RDCU_EHCI_CGATE_QUEUE;
    if (m->Run[0] < m->Run[1] || (m->Run[0] == m->Run[1] && m->RFl[0] < m->RFl[1])) {
        i = m->Run[0];
        m->Run[0] = m->Run[1];                  /* the two runs are alike */
        m->Run[1] = i;
        i = m->RFl[0];
        m->RFl[0] = m->RFl[1];
        m->RFl[1] = i;
    }
    GmKeep(m);
    if (m->G.Lost >= RDCU_EHCI_CGATE_LOST) {
        m->G.Lost = RDCU_EHCI_CGATE_LOST - 1;
        GmKeep(m);
    }
}

static void GmOwed(GATE_MODEL *m, int Fl)
{
    if (Fl & RDCU_EHCI_CGATE_WAKE) {
        m->Event[m->G.First - m->W] = 1;
    }
}

/* One step of a holder at Step: inside, it lets the gate go and wakes; then
   the queue. Answers the next step, DoneAt once done. */
static int GmStep(GATE_MODEL *m, int Step, int *Fl, int DoneAt)
{
    if (Step == GM_INSIDE) {
        *Fl = RdcuEhciCoreGateLeave(&m->G);
        GmOwed(m, *Fl);
        return GM_QUEUE;
    }
    if (*Fl & RDCU_EHCI_CGATE_QUEUE) {
        m->Queued = 1;
    }
    *Fl = 0;
    return DoneAt;
}

static int GmTry(GATE_MODEL *m, int Refused)
{
    if (RdcuEhciCoreGateTry(&m->G) == RDCU_EHCI_CGATE_TAKEN) {
        m->Owed = 0;
        return GM_INSIDE;
    }
    m->Owed = 1;
    return Refused;
}

/* Every step from one state. */
static void GmExpand(const unsigned char *From)
{
    GATE_MODEL m;
    int moved = 0;
    int waiting = 0;
    int i;

    for (i = 0; i < GM_THREADS; i++) {
        GmUnpack(From, &m);
        if (m.Pc[i] == GM_WAIT) {
            waiting = 1;
            m.Pc[i] = 0;                /* the wait ends early */
            GmReach(&m);
            GmUnpack(From, &m);         /* it gives up */
            m.Fl[i] = RdcuEhciCoreGateGiveUp(&m.G, &m.W[i]);
            GmOwed(&m, m.Fl[i]);
            m.Event[i] = 0;             /* its record is gone */
            m.Pc[i] = GM_QUEUE;
            GmReach(&m);
            GmUnpack(From, &m);
            if (!m.Event[i]) {
                continue;
            }
            m.Event[i] = 0;
            m.Pc[i] = 0;
        } else if (m.Pc[i] == 0) {
            int due = !m.G.Held && m.W[i].Woken;

            if (RdcuEhciCoreGateEnter(&m.G, &m.W[i]) == RDCU_EHCI_CGATE_TAKEN) {
                m.Pc[i] = GM_INSIDE;
                m.Event[i] = 0;
            } else {
                m.Pc[i] = GM_WAIT;
                gmShut += due;
            }
            m.G.Turns = 0;
        } else if (m.Pc[i] == GM_DONE) {
            m.Pc[i] = 0;                /* it enters again: a free move */
            GmReach(&m);
            continue;
        } else {
            m.Pc[i] = GmStep(&m, m.Pc[i], &m.Fl[i], GM_DONE);
        }
        moved = 1;
        GmReach(&m);
    }
    GmUnpack(From, &m);
    if (m.Timer == GM_DONE && m.G.First != NULL) {
        for (i = 0; i < 2; i++) {
            GmUnpack(From, &m);
            m.G.Late = i ? RDCU_EHCI_CGATE_LATE - 1 : 0;
            m.TFl = RdcuEhciCoreGateTick(&m.G);
            m.G.Late = 0;
            GmOwed(&m, m.TFl);
            m.Timer = GM_QUEUE;
            GmReach(&m);
        }
    }
    GmUnpack(From, &m);
    if (m.Timer == GM_DONE) {
        m.Timer = GmTry(&m, GM_DONE);
    } else {
        m.Timer = GmStep(&m, m.Timer, &m.TFl, GM_DONE);
        moved = 1;
    }
    GmReach(&m);
    for (i = 0; i < GM_RUNS; i++) {
        GmUnpack(From, &m);
        if (m.Run[i] == 0 && !m.Queued) {
            continue;
        }
        if (m.Run[i] == 0) {
            m.Queued = 0;
            m.Run[i] = GmTry(&m, 0);
        } else {
            m.Run[i] = GmStep(&m, m.Run[i], &m.RFl[i], 0);
        }
        moved = 1;
        GmReach(&m);
    }
    if (!moved) {
        GmUnpack(From, &m);
        gmEnds++;
        gmStuck += waiting;
        gmBad += m.G.Held || m.G.Missed || m.G.First != NULL || m.G.Last != NULL || m.Owed;
    }
}

/* Progress. A is first, woken and never runs. B waits behind it; C comes
   and goes; DPCs of another processor take the gate at the worst moments.
   B comes before the next look once it is woken, and no hold of a DPC lasts
   beyond one look. Every order: the looks until B is in. */
typedef struct {
    RDCU_EHCI_CGATE G;
    RDCU_EHCI_CWAITER W[3];     /* A, B, C */
    int B, C;                   /* 0 to enter, GM_WAIT asleep, GM_INSIDE */
    int Dpc;                    /* inside */
    int Seen;                   /* looks during this hold */
    int Looks;
} PROGRESS;

#define PG_STATES 400000
#define PG_LOOKS  40
/* the looks that move A; the losses that make DPCs stand back, begun again
   by each thread that passes at that moment; and those threads' holds */
#define PG_BOUND  (RDCU_EHCI_CGATE_LATE + RDCU_EHCI_CGATE_LOST * (1 + RDCU_EHCI_CGATE_PASSES) + RDCU_EHCI_CGATE_PASSES)
static PROGRESS *pgSeen;
static int pgCount, pgWorst;

static void PgReach(PROGRESS *p)
{
    static int hash[1 << 20];
    PROGRESS n = *p;
    const unsigned char *b = (const unsigned char *)&n;
    unsigned long h = 2166136261UL;
    unsigned int i;

    if (pgCount == 0) {
        memset(hash, 0, sizeof(hash));
    }
    if (n.Looks > pgWorst) {
        pgWorst = n.Looks;
    }
    if (n.Looks >= PG_LOOKS || pgCount == PG_STATES) {
        return;
    }
    n.G.Turns = 0;
    n.G.First = (RDCU_EHCI_CWAITER *)(n.G.First == NULL ? 0 : n.G.First - p->W + 1);
    n.G.Last = (RDCU_EHCI_CWAITER *)(n.G.Last == NULL ? 0 : n.G.Last - p->W + 1);
    for (i = 0; i < 3; i++) {
        n.W[i].Next = (RDCU_EHCI_CWAITER *)(n.W[i].Next == NULL ? 0 : n.W[i].Next - p->W + 1);
    }
    for (i = 0; i < sizeof(n); i++) {
        h = (h ^ b[i]) * 16777619UL;
    }
    h ^= h >> 15;
    for (h &= (1 << 20) - 1; hash[h] != 0; h = (h + 1) & ((1 << 20) - 1)) {
        if (memcmp(&pgSeen[hash[h] - 1], &n, sizeof(n)) == 0) {
            return;
        }
    }
    pgSeen[pgCount] = n;
    hash[h] = ++pgCount;
}

static void PgLoad(PROGRESS *p, int at)
{
    int i;

    *p = pgSeen[at];
    p->G.First = p->G.First == NULL ? NULL : &p->W[(size_t)p->G.First - 1];
    p->G.Last = p->G.Last == NULL ? NULL : &p->W[(size_t)p->G.Last - 1];
    for (i = 0; i < 3; i++) {
        p->W[i].Next = p->W[i].Next == NULL ? NULL : &p->W[(size_t)p->W[i].Next - 1];
    }
}

static void PgRelease(PROGRESS *p)
{
    (void)RdcuEhciCoreGateLeave(&p->G);
    p->Seen = 0;
}

static void test_gate_progress(void)
{
    PROGRESS p;
    int at;

    pgSeen = (PROGRESS *)malloc(PG_STATES * sizeof(*pgSeen));
    CHECK(pgSeen != NULL, "memory for the progress walk");
    if (pgSeen == NULL) {
        return;
    }
    pgCount = pgWorst = 0;
    memset(&p, 0, sizeof(p));
    (void)RdcuEhciCoreGateTry(&p.G);
    (void)RdcuEhciCoreGateEnter(&p.G, &p.W[0]);
    (void)RdcuEhciCoreGateEnter(&p.G, &p.W[1]);
    PgRelease(&p);
    p.B = GM_WAIT;
    PgReach(&p);
    for (at = 0; at < pgCount; at++) {
        PgLoad(&p, at);
        if (p.B == GM_WAIT && p.W[1].Woken) {           /* B comes */
            if (RdcuEhciCoreGateEnter(&p.G, &p.W[1]) != RDCU_EHCI_CGATE_TAKEN) {
                PgReach(&p);
            }
        } else if (!(p.G.Held && p.Seen)) {             /* a look */
            (void)RdcuEhciCoreGateTick(&p.G);
            p.Seen = p.G.Held;
            p.Looks++;
            PgReach(&p);
        }
        PgLoad(&p, at);
        if (p.Dpc) {
            p.Dpc = 0;
            PgRelease(&p);
        } else if (RdcuEhciCoreGateTry(&p.G) == RDCU_EHCI_CGATE_TAKEN) {
            p.Dpc = 1;
        }
        PgReach(&p);
        PgLoad(&p, at);
        if (p.C == GM_INSIDE) {
            p.C = 0;
            PgRelease(&p);
            PgReach(&p);
        } else if (p.C == 0 || p.W[2].Woken) {
            p.C = RdcuEhciCoreGateEnter(&p.G, &p.W[2]) == RDCU_EHCI_CGATE_TAKEN ? GM_INSIDE : GM_WAIT;
            PgReach(&p);
        }
    }
    printf("gate progress: %d states, %d looks at most\n", pgCount, pgWorst);
    CHECK(pgCount > 100 && pgCount < PG_STATES, "the progress walk reached every state");
    CHECK(pgWorst <= PG_BOUND, "a waiter behind one that never runs gets in within a bounded number of looks");
    free(pgSeen);
}

static void GmWalk(void)
{
    GATE_MODEL m;
    unsigned long at;

    gmStore = (unsigned char *)malloc(GM_STATES * GM_KEY);
    gmTable = (unsigned long *)calloc(GM_HASH, sizeof(*gmTable));
    gmCount = gmEnds = gmBad = gmStuck = gmTwoInside = gmShut = gmAsleep = gmFull = 0;
    CHECK(gmStore != NULL && gmTable != NULL, "memory for the walk");
    if (gmStore == NULL || gmTable == NULL) {
        return;
    }
    memset(&m, 0, sizeof(m));
    m.Timer = GM_DONE;
    GmReach(&m);
    for (at = 0; at < gmCount; at++) {
        GmExpand(gmStore + at * GM_KEY);
    }
    printf("gate walk: %lu states, %lu ends\n", gmCount, gmEnds);
    free(gmStore);
    free(gmTable);
}

/* The rundown at the unload on one processor (record 0023, section 5.1):
   the unload's steps (the timer told to close, its last run waited for, the
   poll DPC closed and queued once in one step at DISPATCH_LEVEL, its last
   run waited for) in every order
   with the timer's runs (each re-arming it unless it saw the close, and
   each maybe queueing the poll DPC through a release) and the poll DPC's
   runs. A DPC's run is one step: on one processor no thread runs during
   it. At every end the unload has returned, no timer is armed and nothing
   is queued; no run comes after the unload's last wait has ended. */
typedef struct RundownModel {
    int Pc;         /* the unload: 0 close the timer, 1 wait, 2 close the poll and queue it, 4 wait, 5 returned */
    int Armed;
    int Closing;
    int TEnded;
    int Closed;
    int Queued;
    int Ended;
    int Fires;      /* timer runs so far, bounded */
} RUNDOWN_MODEL;

static unsigned long rdEnds;
static unsigned long rdBad;

static void RdWalk(const RUNDOWN_MODEL *s)
{
    RUNDOWN_MODEL m;
    int moved = 0;
    int q;

    m = *s;
    if (m.Pc == 0) {
        m.Closing = 1;
        m.Pc = 1;
    } else if (m.Pc == 1 && m.TEnded) {
        m.Pc = 2;
    } else if (m.Pc == 2) {
        m.Closed = 1;
        m.Queued = 1;
        m.Pc = 4;
    } else if (m.Pc == 4 && m.Ended) {
        m.Pc = 5;
    } else {
        m.Pc = -1;
    }
    if (m.Pc != -1) {
        moved = 1;
        RdWalk(&m);
    }
    for (q = 0; q < 2; q++) {
        m = *s;
        if (!m.Armed || (!m.Closing && m.Fires >= 3)) {
            break;
        }
        m.Armed = 0;
        m.Fires++;
        if (m.Closing) {
            if (q) {
                break;
            }
            m.TEnded = 1;
        } else {
            if (q && !m.Closed) {
                m.Queued = 1;   /* its poll's release found a mark */
            }
            m.Armed = 1;
        }
        moved = 1;
        RdWalk(&m);
    }
    m = *s;
    if (m.Queued) {
        if (s->Pc == 5) {
            rdBad++;            /* a run after the unload returned */
        }
        m.Queued = 0;
        if (m.Closed) {
            m.Ended = 1;
        }
        moved = 1;
        RdWalk(&m);
    }
    if (!moved) {
        rdEnds++;
        if (s->Pc != 5 || s->Armed || s->Queued) {
            rdBad++;
        }
    }
}

/* Keep the real gate held for a scripted sequence of kernel wait answers. */
typedef unsigned char KIRQL;
typedef struct {
    __int64 QuadPart;
} LARGE_INTEGER;

#define Executive 0
#define KernelMode 0
typedef unsigned char BOOLEAN;

#define FALSE 0
#define TRUE 1
#define STATUS_SUCCESS 0

typedef struct {
    int Ready;              /* made by KeInitializeEvent */
    int Set;
} KEVENT;
#define SynchronizationEvent 1
static int CoreGate;
static RDCU_EHCI_CGATE CoreState;
static BOOLEAN CoreHoldLogged;
static int *CoreOwner;
static int GateThread, GateLocked;
static unsigned int GateWaits, GateDelays, GateWaitCount;
static unsigned int GateDelaysBeforeSuccess, GateLimit;
static unsigned int GateSuccessAt, GateSuccesses;
static unsigned int GateReleaseDelay, GateTurnDelay, GateLogs;
static int GateOtherThread;
static RDCU_EHCI_CWAITER GateOtherWaiter;
#define LOG_ERR 1

static void UsbLog(int level, const char *format, unsigned int count)
{
    CHECK(level == LOG_ERR && format != NULL && !GateLocked,
          "the exhausted wait logged with the gate unlocked");
    CHECK_EQ(count, GateLimit, "the log reports the unsatisfied wait count");
    GateLogs++;
}
static const unsigned long *GateWaitAnswers;

static void KeAcquireSpinLock(int *lock, KIRQL *irql)
{
    CHECK(lock == &CoreGate && !GateLocked, "core gate lock acquired");
    GateLocked = 1;
    *irql = 0;
}

static void KeReleaseSpinLock(int *lock, KIRQL irql)
{
    CHECK(lock == &CoreGate && GateLocked && irql == 0, "core gate lock released");
    GateLocked = 0;
}

static void GateInitEvent(KEVENT *event, int type, int state)
{
    CHECK(type == SynchronizationEvent && !state && !GateLocked, "a waiter's own event is made clear");
    event->Ready = 1;
    event->Set = 0;
}

static void GateSetEvent(KEVENT *event, int increment, int wait)
{
    CHECK(GateLocked && event->Ready && increment >= 0 && !wait, "a waiter is woken under CoreGate");
    event->Set = 1;
}

static BOOLEAN GatePollQueue(void)
{
    CHECK(!GateLocked, "the poll is queued outside CoreGate");
    return TRUE;
}

static unsigned long KeWaitForSingleObject(KEVENT *event, int reason, int mode,
                                          int alertable, const void *timeout)
{
    unsigned long answer;

    CHECK(event->Ready && !GateLocked && reason == Executive &&
          mode == KernelMode && !alertable && timeout == NULL,
          "unlocked nonalertable kernel wait on the waiter's own event");
    if (GateWaits != 0) {
        CHECK_EQ(GateDelays, GateWaits - GateSuccesses,
                 "one 1 ms delay before each retry of an unsatisfied wait");
    }
    answer = GateWaits + 1 == GateSuccessAt ? STATUS_SUCCESS :
             GateWaitAnswers != NULL ? GateWaitAnswers[GateWaits] : 0xFFFFFFFFUL;
    GateWaits++;
    if (answer == STATUS_SUCCESS) {
        GateDelaysBeforeSuccess = GateDelays;
        GateSuccesses++;
    }
    if (GateWaits == GateWaitCount) {
        (void)RdcuEhciCoreGateLeave(&CoreState);
    }
    return answer;
}

void KeDelayExecutionThread(int mode, int alertable, const LARGE_INTEGER *due)
{
    CHECK(!GateLocked && mode == KernelMode && !alertable,
          "the retry delay is an unlocked nonalertable kernel delay");
    GateDelays++;
    CHECK(due->QuadPart == -10000L, "a relative 1 ms delay");
    if (GateDelays == GateReleaseDelay) {
        (void)RdcuEhciCoreGateLeave(&CoreState);
    }
    if (GateTurnDelay != 0 && GateDelays == GateTurnDelay) {
        /* let go, and taken by a thread that passes */
        (void)RdcuEhciCoreGateLeave(&CoreState);
        (void)RdcuEhciCoreGateEnter(&CoreState, &GateOtherWaiter);
    }
}

static int *KeGetCurrentThread(void)
{
    return &GateThread;
}

#define KeInitializeEvent GateInitEvent
#define KeSetEvent GateSetEvent
#define PollQueue GatePollQueue
#include "test_ehci_coreenter.inc"
#undef KeInitializeEvent
#undef KeSetEvent
#undef PollQueue

static void test_gate_wait(void)
{
    static const unsigned long answers[] = { 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0 };

    memset(&CoreState, 0, sizeof(CoreState));
    memset(&GateOtherWaiter, 0, sizeof(GateOtherWaiter));
    CHECK_EQ(RdcuEhciCoreGateEnter(&CoreState, &GateOtherWaiter), RDCU_EHCI_CGATE_TAKEN,
             "the gate is taken for the other thread");
    CoreOwner = NULL;
    GateWaitAnswers = answers;
    GateWaitCount = sizeof(answers) / sizeof(answers[0]);
    GateWaits = GateDelays = GateDelaysBeforeSuccess = 0;
    GateReleaseDelay = GateLogs = 0;
    CHECK(CoreEnter(CorePass), "the gate is taken after successful wait");
    CHECK_EQ(GateWaits, GateWaitCount, "retried until the owner left");
    CHECK_EQ(GateDelays, GateDelaysBeforeSuccess, "no delay after a successful gate wait");
    CHECK(CoreOwner == &GateThread, "the retry acquired ownership");
}

static void test_gate_wait_bound(void)
{
    static const unsigned int limits[] = { 100, 600000 };
    unsigned int caller;

    GateWaitAnswers = NULL;
    for (caller = 0; caller < sizeof(limits) / sizeof(limits[0]); caller++) {
        unsigned int bound = limits[caller];
        unsigned int kind = caller == 0 ? CorePass : CoreRequest;

        memset(&CoreState, 0, sizeof(CoreState));
        CHECK(CoreEnter(CorePass), "the free gate can be acquired for a fresh hold");
        CoreOwner = &GateOtherThread;
        GateLimit = bound;
        GateWaitCount = bound + 1;   /* Let an old unbounded body finish. */
        GateReleaseDelay = bound + 2;
        GateWaits = GateDelays = GateLogs = GateSuccessAt = GateSuccesses = 0;
        CHECK(!CoreEnter(kind), "the entry reports failure at its limit");
        CHECK_EQ(GateWaits, bound, "no event wait past the limit");
        CHECK_EQ(GateDelays, bound, "no polling after the final yield");
        CHECK(CoreOwner == &GateOtherThread && CoreState.Held,
              "failure leaves ownership with the other thread");
        CHECK_EQ(GateLogs, 1, "the first exhaustion is logged for this hold");
        CHECK(CoreState.First == NULL && CoreState.Last == NULL,
              "a caller that gives up leaves no record of its stack behind");
        if (kind == CorePass) {
            GateWaits = GateDelays = 0;
            CHECK(!CoreEnter(kind), "the worker can skip another pass in the same hold");
            CHECK_EQ(GateLogs, 1, "another pass in the same hold does not log again");
        }

        /* let go in the last delay: the caller tries once more */
        GateWaitCount = bound + 1;
        GateReleaseDelay = bound;
        GateWaits = GateDelays = GateLogs = 0;
        CHECK(CoreEnter(kind), "a release in the last delay is not missed");
        CHECK(GateWaits == bound && GateDelays == bound && GateLogs == 0, "at the limit itself");
        CoreOwner = &GateOtherThread;
        /* another turn in the last delay: the limit starts again */
        GateTurnDelay = bound;
        GateReleaseDelay = 2 * bound - 1;
        GateWaitCount = 2 * bound;
        GateWaits = GateDelays = GateLogs = 0;
        CHECK(CoreEnter(kind), "a turn in the last delay starts the limit again");
        CHECK(GateDelays == 2 * bound - 1 && GateLogs == 0, "and the caller waits on");
        GateTurnDelay = 0;

        (void)RdcuEhciCoreGateLeave(&CoreState);
        (void)RdcuEhciCoreGateEnter(&CoreState, &GateOtherWaiter);
        CoreOwner = &GateOtherThread;
        GateWaitCount = GateReleaseDelay = bound - 1;
        GateWaits = GateDelays = GateLogs = 0;
        CHECK(CoreEnter(kind), "an owner that releases below the limit is followed");
        CHECK_EQ(GateWaits, bound - 1, "all waits below the limit are allowed");
        CHECK_EQ(GateDelays, GateWaits, "each unsatisfied wait yields");
        CHECK_EQ(GateLogs, 0, "no failure below the limit");
        CHECK(CoreOwner == &GateThread && CoreState.Held,
              "success returns the gate to the caller");
    }

    CoreOwner = &GateOtherThread;
    GateWaits = GateDelays = GateLogs = GateSuccesses = 0;
    GateLimit = 100;
    GateSuccessAt = 100;
    GateWaitCount = 199;
    GateReleaseDelay = 0;
    CHECK(CoreEnter(CorePass), "a successful wait resets the consecutive limit");
    CHECK_EQ(GateWaits, 199, "both runs below the limit are allowed");
    CHECK_EQ(GateDelays, 198, "only the successful wait skips the yield");
    CHECK_EQ(GateLogs, 0, "a reset of the count prevents exhaustion");
}

/* The transfer event wait uses its own virtual clock and kernel answers. */
typedef __int64 LONGLONG;
typedef long NTSTATUS;
typedef struct {
    int Event;
    int Signaled;
} EHCI_EVENT;

#define PASSIVE_LEVEL 0
#define STATUS_TIMEOUT 0x102L
#define ASSERT(cond) ((void)((cond) || ++EventAssertions))

static RDCU_CLOCK Clock;
static EHCI_EVENT *WaitEvent;
static NTSTATUS EventAnswer;
static KIRQL EventIrql;
static RDCU_U32 EventCancel;
static unsigned int EventWaits, EventDelays, EventMs, EventAssertions;
static unsigned int EventDelaysAtPoll;
static int CancelOnEventWait;

void RdcuEhciPollAll(void)
{
    if (EventWaits != 0) {
        EventDelaysAtPoll = EventDelays;
    }
}

RDCU_U32 RdcuSvcClockMs(void)
{
    return EventMs;
}

RDCU_U32 RdcuSvcWaitCancelled(RDCU_HOST *host)
{
    (void)host;
    return EventCancel;
}

static BOOLEAN EventTake(EHCI_EVENT *event)
{
    if (event->Signaled) {
        event->Signaled = 0;
        return TRUE;
    }
    return FALSE;
}

static void KeStallExecutionProcessor(ULONG us)
{
    (void)us;
}

void RdcuSvcStall(RDCU_U32 us)
{
    CHECK_EQ(us, 100, "the raised IRQL fallback is a short stall");
    WaitEvent->Signaled = 1;
}

static KIRQL KeGetCurrentIrql(void)
{
    return EventIrql;
}

static NTSTATUS EhciEventWait(int *event, int reason, int mode, int alertable,
                              const LARGE_INTEGER *due)
{
    CHECK(event == &WaitEvent->Event && reason == Executive &&
          mode == KernelMode && !alertable && EventIrql == PASSIVE_LEVEL,
          "the kernel waits on the event at PASSIVE_LEVEL");
    CHECK(due->QuadPart == -100000L, "the wait uses a relative 10 ms slice");
    EventWaits++;
    if (EventAnswer == STATUS_TIMEOUT) {
        EventMs += 10;
    }
    if (EventWaits == 2 || EventAnswer == STATUS_SUCCESS) {
        WaitEvent->Signaled = 1;
    }
    if (CancelOnEventWait) {
        EventCancel = RDCU_CANCEL_STOPPING;
    }
    return EventAnswer;
}

static void EhciEventDelay(int mode, int alertable, const LARGE_INTEGER *due)
{
    CHECK(mode == KernelMode && !alertable && EventIrql == PASSIVE_LEVEL &&
          due->QuadPart == -10000L, "the event retry yields for one relative millisecond");
    EventDelays++;
    EventMs++;
}

#define KeWaitForSingleObject EhciEventWait
#define KeDelayExecutionThread EhciEventDelay
#include "test_ehci_eventwait.inc"
#undef KeDelayExecutionThread
#undef KeWaitForSingleObject
#undef ASSERT

static void reset_event_wait(RDCU_EVENT *storage, NTSTATUS answer)
{
    memset(storage, 0, sizeof(*storage));
    WaitEvent = (EHCI_EVENT *)storage;
    EventAnswer = answer;
    EventIrql = PASSIVE_LEVEL;
    EventCancel = RDCU_CANCEL_NONE;
    EventWaits = EventDelays = EventMs = EventAssertions = EventDelaysAtPoll = 0;
    CancelOnEventWait = 0;
}

static void test_event_wait(void)
{
    RDCU_EVENT storage;
    RDCU_HOST *host = NULL;

    (void)RdcuClockInit(&Clock, 0, 10000UL);
    reset_event_wait(&storage, -1);
    CHECK_EQ(RdcuSvcEventWait(host, &storage, 30), RDCU_WAIT_SIGNALLED,
             "the transfer wait retries an unexpected answer");
    CHECK(EventWaits == 2 && EventDelays == 2 && EventDelaysAtPoll == 2,
          "each unexpected answer yields before the next poll");

    reset_event_wait(&storage, STATUS_TIMEOUT);
    CHECK_EQ(RdcuSvcEventWait(host, &storage, 30), RDCU_WAIT_SIGNALLED,
             "an ordinary slice timeout also rechecks completion");
    CHECK(EventWaits == 2 && EventDelays == 0, "ordinary timeouts already waited");

    reset_event_wait(&storage, STATUS_SUCCESS);
    CancelOnEventWait = 1;
    CHECK_EQ(RdcuSvcEventWait(host, &storage, 30), RDCU_WAIT_CANCELLED,
             "cancellation retains precedence over a simultaneous signal");
    CHECK(EventWaits == 1 && EventDelays == 0 && WaitEvent->Signaled,
          "a successful wake does not yield or consume the cancelled signal");

    reset_event_wait(&storage, -1);
    EventIrql = 2;
    CHECK_EQ(RdcuSvcEventWait(host, &storage, 30), RDCU_WAIT_SIGNALLED,
             "a raised IRQL caller retains the existing stall fallback");
    CHECK(EventWaits == 0 && EventDelays == 0 && EventAssertions == 1,
          "the raised IRQL block boundary asserts without a kernel wait");
}

static void test_gate(void)
{
    RDCU_EHCI_CGATE g, h;
    RDCU_EHCI_CWAITER a, b, c;
    RUNDOWN_MODEL r;
    int i;

    memset(&g, 0, sizeof(g));
    memset(&a, 0, sizeof(a));
    b = c = a;
    CHECK(RDCU_EHCI_CGATE_PASSES == 2 && RDCU_EHCI_CGATE_LOST == 8 && RDCU_EHCI_CGATE_LATE == 3,
          "the limits are record 0291's");
    CHECK_EQ(RdcuEhciCoreGateEnter(&g, &a), RDCU_EHCI_CGATE_TAKEN, "a free gate is taken by a thread");
    CHECK(!a.Queued && g.First == NULL, "a thread that need not wait is not queued");
    CHECK_EQ(RdcuEhciCoreGateLeave(&g), 0, "no waiter and no mark: the release owes nothing");
    CHECK_EQ(RdcuEhciCoreGateEnter(&g, &a), RDCU_EHCI_CGATE_TAKEN, "taken again");
    CHECK_EQ(RdcuEhciCoreGateEnter(&g, &b), RDCU_EHCI_CGATE_WAIT, "a held gate makes a thread wait");
    CHECK_EQ(g.Missed, 0, "a waiting thread leaves no mark");
    CHECK_EQ(RdcuEhciCoreGateTry(&g), RDCU_EHCI_CGATE_MARKED, "a held gate is not taken by a DPC");
    CHECK_EQ(g.Missed, 1, "the DPC's try leaves its mark");
    CHECK_EQ(RdcuEhciCoreGateLeave(&g), RDCU_EHCI_CGATE_WAKE | RDCU_EHCI_CGATE_QUEUE, "the release after a mark wakes and queues the poll");
    CHECK_EQ(g.Held, 0, "released");
    CHECK_EQ(g.Missed, 0, "the mark is taken by the release that queued");
    CHECK_EQ(RdcuEhciCoreGateTry(&g), RDCU_EHCI_CGATE_TAKEN, "a free gate is taken by a DPC");
    CHECK_EQ(RdcuEhciCoreGateTry(&g), RDCU_EHCI_CGATE_MARKED, "a second processor's DPC marks");
    CHECK_EQ(RdcuEhciCoreGateEnter(&g, &b), RDCU_EHCI_CGATE_WAIT, "a thread waits for a DPC inside");
    CHECK_EQ(RdcuEhciCoreGateLeave(&g), RDCU_EHCI_CGATE_WAKE | RDCU_EHCI_CGATE_QUEUE, "the DPC's release queues again for the other's mark");
    CHECK_EQ(RdcuEhciCoreGateLeave(&g) & RDCU_EHCI_CGATE_QUEUE, 0, "no mark, no poll owed");

    /* b waits. a takes the free gate again and again: a few times only. */
    for (i = 0; i < RDCU_EHCI_CGATE_PASSES; i++) {
        CHECK_EQ(RdcuEhciCoreGateEnter(&g, &a), RDCU_EHCI_CGATE_TAKEN, "a few entries may pass the first waiter");
        CHECK(RdcuEhciCoreGateLeave(&g) & RDCU_EHCI_CGATE_WAKE, "each release wakes the first waiter");
    }
    CHECK_EQ(RdcuEhciCoreGateEnter(&g, &a), RDCU_EHCI_CGATE_WAIT, "then the thread waits behind it");
    CHECK_EQ(RdcuEhciCoreGateEnter(&g, &a), RDCU_EHCI_CGATE_WAIT, "a wait that ends early keeps its place");
    CHECK_EQ(RdcuEhciCoreGateEnter(&g, &c), RDCU_EHCI_CGATE_WAIT, "a third waits behind both");
    CHECK(g.First == &b && b.Next == &a && a.Next == &c && g.Last == &c, "the queue is in order");
    /* DPCs of another processor. One that finds the gate free is let in,
       however often, while the first waiter does not come. */
    for (i = 0; i < 1000; i++) {
        CHECK_EQ(RdcuEhciCoreGateTry(&g), RDCU_EHCI_CGATE_TAKEN, "a waiter that does not run holds no DPC off");
        CHECK(RdcuEhciCoreGateLeave(&g) & RDCU_EHCI_CGATE_WAKE, "a DPC's release wakes the first waiter");
    }
    /* It comes, and finds one inside each time: then DPCs stand back. */
    CHECK_EQ(g.Lost, 1, "b has come once already, to a DPC's hold");
    for (i = 1; i < RDCU_EHCI_CGATE_LOST; i++) {
        CHECK_EQ(RdcuEhciCoreGateTry(&g), RDCU_EHCI_CGATE_TAKEN, "a DPC is in first");
        CHECK_EQ(RdcuEhciCoreGateEnter(&g, &b), RDCU_EHCI_CGATE_WAIT, "the woken first waiter finds it held");
        CHECK_EQ(RdcuEhciCoreGateEnter(&g, &b), RDCU_EHCI_CGATE_WAIT, "a second look at the same hold does not count");
        CHECK(RdcuEhciCoreGateLeave(&g) & RDCU_EHCI_CGATE_WAKE, "and is woken again");
    }
    CHECK_EQ(g.Lost, RDCU_EHCI_CGATE_LOST, "each loss is counted once");
    CHECK_EQ(RdcuEhciCoreGateTry(&g), RDCU_EHCI_CGATE_MARKED, "then a DPC marks, the gate free");
    h = g;
    CHECK_EQ(RdcuEhciCoreGateTick(&h), RDCU_EHCI_CGATE_WAKE | RDCU_EHCI_CGATE_QUEUE, "at the next look at most its poll is queued");
    CHECK_EQ(RdcuEhciCoreGateTry(&h), RDCU_EHCI_CGATE_TAKEN, "and let in");
    CHECK_EQ(RdcuEhciCoreGateEnter(&g, &b), RDCU_EHCI_CGATE_TAKEN, "the first waiter is in");
    CHECK(!b.Queued && b.Next == NULL && g.First == &a && g.Lost == 0, "and off the queue, the count begun again");
    CHECK_EQ(RdcuEhciCoreGateLeave(&g), RDCU_EHCI_CGATE_WAKE | RDCU_EHCI_CGATE_QUEUE, "its release makes the marked poll");
    /* A free gate is never left to a waiter that is gone. */
    CHECK_EQ(RdcuEhciCoreGateGiveUp(&g, &a), RDCU_EHCI_CGATE_WAKE, "the first gives up: the next is woken");
    CHECK(!a.Queued && g.First == &c && g.Last == &c, "the queue holds the one that is left");
    g.Missed = 1;
    CHECK_EQ(RdcuEhciCoreGateGiveUp(&g, &c), RDCU_EHCI_CGATE_QUEUE, "the last gives up: a poll still owed is queued");
    CHECK(g.First == NULL && g.Last == NULL && !g.Held && !g.Missed, "nothing is left");
    CHECK_EQ(RdcuEhciCoreGateGiveUp(&g, &c), 0, "a record not queued changes nothing");
    (void)RdcuEhciCoreGateEnter(&g, &a);
    (void)RdcuEhciCoreGateEnter(&g, &b);
    (void)RdcuEhciCoreGateEnter(&g, &c);
    CHECK_EQ(RdcuEhciCoreGateGiveUp(&g, &c), 0, "the last of two gives up while the gate is held");
    CHECK(g.First == &b && g.Last == &b && b.Next == NULL, "the end of the queue is right");

    /* A long lawful hold: the waiters have looked, nobody is moved. */
    (void)RdcuEhciCoreGateEnter(&g, &c);
    (void)RdcuEhciCoreGateEnter(&g, &b);
    for (i = 0; i < 100; i++) {
        CHECK_EQ(RdcuEhciCoreGateTick(&g), 0, "a look at a held gate wakes nobody");
    }
    CHECK(g.First == &b && g.Last == &c && g.Late == 0, "a waiter that found the gate held is not late");
    /* A first waiter that the system holds still loses its place. */
    (void)RdcuEhciCoreGateLeave(&g);
    CHECK_EQ(RdcuEhciCoreGateTick(&g), 0, "the first look after its wake");
    CHECK_EQ(RdcuEhciCoreGateTick(&g), 0, "the second");
    CHECK_EQ(RdcuEhciCoreGateTick(&g), RDCU_EHCI_CGATE_WAKE, "at the third the next is woken");
    CHECK(g.First == &c && g.Last == &b && b.Queued && b.Next == NULL, "the late one is behind it");
    CHECK_EQ(RdcuEhciCoreGateEnter(&g, &c), RDCU_EHCI_CGATE_TAKEN, "the next is in");
    CHECK_EQ(RdcuEhciCoreGateLeave(&g), RDCU_EHCI_CGATE_WAKE, "and the late one's turn comes again");
    CHECK_EQ(RdcuEhciCoreGateTick(&g) | RdcuEhciCoreGateTick(&g), 0, "two looks");
    g.Missed = 1;
    CHECK_EQ(RdcuEhciCoreGateTick(&g), RDCU_EHCI_CGATE_WAKE | RDCU_EHCI_CGATE_QUEUE, "a poll still owed is made");
    CHECK(g.First == &b && g.Last == &b && b.Next == NULL, "alone it stays the first");
    CHECK_EQ(RdcuEhciCoreGateEnter(&g, &b), RDCU_EHCI_CGATE_TAKEN, "and gets in when it runs");
    (void)RdcuEhciCoreGateLeave(&g);
    CHECK_EQ(RdcuEhciCoreGateTick(&g) | RdcuEhciCoreGateTick(&g) | RdcuEhciCoreGateTick(&g) | RdcuEhciCoreGateTick(&g), 0,
             "no waiter, nothing to do");
    /* Every look falls into a DPC's hold: the late one is moved all the
       same, and the release wakes the next. */
    memset(&g, 0, sizeof(g));
    memset(&a, 0, sizeof(a));
    b = c = a;
    (void)RdcuEhciCoreGateEnter(&g, &c);
    (void)RdcuEhciCoreGateEnter(&g, &a);
    (void)RdcuEhciCoreGateEnter(&g, &b);
    (void)RdcuEhciCoreGateLeave(&g);
    for (i = 0; i < RDCU_EHCI_CGATE_LATE; i++) {
        CHECK(g.First == &a, "a is first");
        (void)RdcuEhciCoreGateTry(&g);
        CHECK_EQ(RdcuEhciCoreGateTick(&g), 0, "a look into a DPC's hold");
        CHECK_EQ(RdcuEhciCoreGateLeave(&g), RDCU_EHCI_CGATE_WAKE, "the DPC leaves");
    }
    CHECK(g.First == &b && b.Woken && a.Woken, "b was woken by the last release");
    /* A DPC turned away, then a passing thread in at the look: the poll is
       not turned away again after it. */
    g.Lost = RDCU_EHCI_CGATE_LOST;
    CHECK_EQ(RdcuEhciCoreGateTry(&g), RDCU_EHCI_CGATE_MARKED, "turned away");
    CHECK_EQ(RdcuEhciCoreGateEnter(&g, &c), RDCU_EHCI_CGATE_TAKEN, "a thread passes");
    (void)RdcuEhciCoreGateTick(&g);
    CHECK_EQ(RdcuEhciCoreGateLeave(&g), RDCU_EHCI_CGATE_WAKE | RDCU_EHCI_CGATE_QUEUE, "the release queues the poll");
    CHECK_EQ(RdcuEhciCoreGateTry(&g), RDCU_EHCI_CGATE_TAKEN, "and it is let in");
    (void)RdcuEhciCoreGateLeave(&g);

    /* Two live waiters, the timer always just ahead of the one that comes:
       each was moved back, and still gets in. */
    memset(&g, 0, sizeof(g));
    memset(&a, 0, sizeof(a));
    b = c = a;
    (void)RdcuEhciCoreGateEnter(&g, &c);
    (void)RdcuEhciCoreGateEnter(&g, &a);
    (void)RdcuEhciCoreGateEnter(&g, &b);
    (void)RdcuEhciCoreGateLeave(&g);
    (void)RdcuEhciCoreGateTick(&g);
    (void)RdcuEhciCoreGateTick(&g);
    CHECK_EQ(RdcuEhciCoreGateTick(&g), RDCU_EHCI_CGATE_WAKE, "a is late: b is woken too");
    CHECK(g.First == &b && a.Woken && b.Woken, "a is behind b and keeps its wake");
    CHECK_EQ(RdcuEhciCoreGateEnter(&g, &a), RDCU_EHCI_CGATE_TAKEN, "a comes to the free gate and is in");
    CHECK(g.First == &b && g.Last == &b && !a.Woken, "b is first and alone");
    CHECK_EQ(RdcuEhciCoreGateEnter(&g, &b), RDCU_EHCI_CGATE_WAIT, "b finds it held and has used its wake");
    CHECK_EQ(RdcuEhciCoreGateLeave(&g), RDCU_EHCI_CGATE_WAKE, "and is woken by the release");
    CHECK_EQ(RdcuEhciCoreGateEnter(&g, &b), RDCU_EHCI_CGATE_TAKEN, "b is in");

    GmWalk();
    CHECK(gmEnds > 0 && !gmFull, "the walk reached every state");
    CHECK_EQ(gmTwoInside, 0, "no order puts two inside the gate");
    CHECK_EQ(gmAsleep, 0, "a free gate's first waiter is always woken or on its way");
    CHECK_EQ(gmShut, 0, "a woken waiter that comes to a free gate gets in");
    CHECK_EQ(gmStuck, 0, "no order leaves a thread waiting with no wake owed");
    CHECK_EQ(gmBad, 0, "every end: gate free, no mark, no waiter, no poll lost");

    memset(&r, 0, sizeof(r));
    r.Armed = 1;
    rdEnds = rdBad = 0;
    RdWalk(&r);
    CHECK(rdEnds > 0, "the rundown walked its orders to their ends");
    CHECK_EQ(rdBad, 0, "every rundown ends with the unload returned, no timer armed, nothing queued, no run after");

    CHECK_EQ(RdcuEhciTimerPolls(1000, 950, 100), 0, "a pass 50 ms ago: no poll");
    CHECK_EQ(RdcuEhciTimerPolls(1000, 900, 100), 0, "a pass exactly 100 ms ago: no poll");
    CHECK_EQ(RdcuEhciTimerPolls(1000, 899, 100), 1, "a pass 101 ms ago: the timer polls");
    CHECK_EQ(RdcuEhciTimerPolls(0xFFFFFFF8UL, 0xFFFFFFF0UL, 100), 0, "8 ms, the stall reaching past the wrap: no poll");
    CHECK_EQ(RdcuEhciTimerPolls(40, 0xFFFFFFF0UL, 100), 0, "across the clock's wrap, 56 ms: no poll");
    CHECK_EQ(RdcuEhciTimerPolls(200, 0xFFFFFFF0UL, 100), 1, "across the wrap, 216 ms: the timer polls");
}


/* Record 0079: one drive offering both transports, with real endpoint
   descriptors so selection and ids use the same shape as the bus. */
static const UCHAR xport_device[] = {
    18, 1, 0, 2, 0, 0, 0, 64, 0x34, 0x12, 0x78, 0x56, 0, 1, 0, 0, 0, 1
};

static const UCHAR xport_dual[] = {
    9, 2, 69, 0, 1, 1, 0, 0x80, 50,
    9, 4, 0, 0, 2, 8, 6, 0x50, 0,
    7, 5, 0x81, 2, 0, 2, 0,
    7, 5, 0x02, 2, 0, 2, 0,
    9, 4, 0, 1, 4, 8, 6, 0x62, 0,
    7, 5, 0x81, 2, 0, 2, 0,
    7, 5, 0x02, 2, 0, 2, 0,
    7, 5, 0x83, 2, 0, 2, 0,
    7, 5, 0x04, 2, 0, 2, 0
};

static void test_xport_flags(void)
{
    RDCU_EHCI_U32 values[RDCU_EHCI_SETTING_COUNT];
    RDCU_EHCI_U8 present[RDCU_EHCI_SETTING_COUNT];
    int row;

    CHECK_EQ(RdcuEhciXportFlags(0, 0), 0, "both values off");
    CHECK_EQ(RdcuEhciXportFlags(1, 0), XHCI_XPORT_F_FORCE_BOT, "force only");
    CHECK_EQ(RdcuEhciXportFlags(0, 1), XHCI_XPORT_F_BOT_OWN_ID, "own id only");
    CHECK_EQ(RdcuEhciXportFlags(5, 7), XHCI_XPORT_F_FORCE_BOT | XHCI_XPORT_F_BOT_OWN_ID,
             "any nonzero values turn the flags on");
    CHECK_EQ(RDCU_EHCI_SETTING_COUNT, 10, "ten EHCI settings");
    CHECK_EQ(test_setting_row("RdcUsbForceBulkOnly"), 6, "force is row 6");
    CHECK_EQ(test_setting_row("RdcUsbBulkOnlyOwnId"), 7, "own id is row 7");
    memset(values, 0, sizeof(values));
    memset(present, 0, sizeof(present));
    for (row = 6; row < 8; row++) {
        CHECK_EQ(RdcuEhciSettingAnswer(TestSettingNames[row], 1, values, present), 1,
                 "absent transport setting: Setup's default 1");
        present[row] = 1;
        CHECK_EQ(RdcuEhciSettingAnswer(TestSettingNames[row], 1, values, present), 0,
                 "present transport setting 0 overrides default 1");
    }
}

static void check_xport(const XHCI_XPORT *x, ULONG transport, ULONG why,
                         ULONG protocol, ULONG alt, ULONG own)
{
    CHECK_EQ(x->Transport, transport, "chosen transport");
    CHECK_EQ(x->Why, why, "transport reason");
    CHECK_EQ(x->Class, protocol ? 8 : 0, "chosen class");
    CHECK_EQ(x->SubClass, protocol ? 6 : 0, "chosen subclass");
    CHECK_EQ(x->Protocol, protocol, "chosen protocol");
    CHECK_EQ(x->Alternate, alt, "chosen alternate");
    CHECK_EQ(x->OwnId, own, "Bulk-Only own instance id");
    CHECK_EQ(x->ShortHardwareId, 1, "short hardware id retained");
}

static void test_xport_decide(void)
{
    UCHAR cfg[96];
    UCHAR dev[18];
    XHCI_XPORT x;
    ULONG flags;
    ULONG i;
    static const ULONG dualFlags[] = {
        0, XHCI_XPORT_F_FORCE_BOT,
        XHCI_XPORT_F_FORCE_BOT | XHCI_XPORT_F_BOT_OWN_ID,
        XHCI_XPORT_F_BOT_OWN_ID, XHCI_XPORT_F_SUPERSPEED,
        XHCI_XPORT_F_SUPERSPEED | XHCI_XPORT_F_HC_STREAMS
    };

    for (i = 0; i < sizeof(dualFlags) / sizeof(dualFlags[0]); i++) {
        flags = dualFlags[i];
        RdcuEhciXportDecide(xport_device, xport_dual, sizeof(xport_dual), 1, 0, 1, 0, flags, &x);
        check_xport(&x, flags & XHCI_XPORT_F_FORCE_BOT ? XHCI_XPORT_BOT : XHCI_XPORT_UAS,
                    flags & XHCI_XPORT_F_FORCE_BOT ? XHCI_XPORT_WHY_BOT_FORCED : XHCI_XPORT_WHY_UAS,
                    flags & XHCI_XPORT_F_FORCE_BOT ? 0x50 : 0x62,
                    flags & XHCI_XPORT_F_FORCE_BOT ? 0 : 1,
                    (flags & XHCI_XPORT_F_FORCE_BOT) && (flags & XHCI_XPORT_F_BOT_OWN_ID) ? 1 : 0);
    }
    /* UAS alone, alternate 0, with four endpoints. */
    memcpy(cfg, xport_dual, 9);
    memcpy(cfg + 9, xport_dual + 32, 37);
    cfg[2] = 46; cfg[12] = 0;
    for (i = 0; i < 2; i++) {
        RdcuEhciXportDecide(xport_device, cfg, 46, 1, 0, 1, 0,
                            i ? XHCI_XPORT_F_FORCE_BOT : 0, &x);
        check_xport(&x, XHCI_XPORT_UAS,
                    i ? XHCI_XPORT_WHY_UAS_ONLY_FORCED : XHCI_XPORT_WHY_UAS_ONLY, 0x62, 0, 0);
    }
    memcpy(cfg, xport_dual, 32);
    cfg[2] = 32;
    RdcuEhciXportDecide(xport_device, cfg, 32, 1, 0, 1, 0, 0, &x);
    check_xport(&x, XHCI_XPORT_NONE, XHCI_XPORT_WHY_NOT_UAS, 0x50, 0, 0);

    memcpy(dev, xport_device, sizeof(dev));
    dev[4] = 8;
    RdcuEhciXportDecide(dev, xport_dual, sizeof(xport_dual), 1, 0, 1, 0, 0, &x);
    check_xport(&x, XHCI_XPORT_NONE, XHCI_XPORT_WHY_NOT_UAS, 0, 0, 0);

    /* Dual interface 3 inside a two-interface configuration. */
    memcpy(cfg, xport_dual, sizeof(xport_dual));
    cfg[2] = 78; cfg[4] = 2; cfg[11] = 3; cfg[34] = 3;
    memcpy(cfg + 69, "\11\4\0\0\0\3\0\0\0", 9);
    RdcuEhciXportDecide(xport_device, cfg, 78, 1, 0, 1, 0, 0, &x);
    check_xport(&x, XHCI_XPORT_NONE, XHCI_XPORT_WHY_NOT_UAS, 0, 0, 0);
    RdcuEhciXportDecide(xport_device, cfg, 78, 0, 3, 1, 0, 0, &x);
    check_xport(&x, XHCI_XPORT_UAS, XHCI_XPORT_WHY_UAS, 0x62, 1, 0);
    RdcuEhciXportDecide(xport_device, cfg, 78, 0, 3, 2, 0, 0, &x);
    check_xport(&x, XHCI_XPORT_NONE, XHCI_XPORT_WHY_NOT_UAS, 0, 0, 0);
    RdcuEhciXportDecide(xport_device, cfg, 78, 0, 3, 1, 9, 0, &x);
    check_xport(&x, XHCI_XPORT_NONE, XHCI_XPORT_WHY_NOT_UAS, 0, 0, 0);

    for (i = 0; i < 3; i++) {
        memcpy(cfg, xport_dual, sizeof(xport_dual));
        if (i == 0) {
            cfg[2]++;
        } else {
            cfg[9] = (UCHAR)(i - 1);
        }
        /* Both paths must discard even a pre-existing BOT answer. */
        for (flags = 0; flags < 2; flags++) {
            memset(&x, 0xA5, sizeof(x));
            RdcuEhciXportDecide(xport_device, cfg, sizeof(xport_dual), (int)flags, 0, 1, 0,
                                XHCI_XPORT_F_FORCE_BOT | XHCI_XPORT_F_BOT_OWN_ID, &x);
            check_xport(&x, XHCI_XPORT_NONE, XHCI_XPORT_WHY_NOT_UAS, 0, 0, 0);
        }
    }
    RdcuEhciXportDecide(NULL, xport_dual, sizeof(xport_dual), 1, 0, 1, 0, 0, &x);
    check_xport(&x, XHCI_XPORT_NONE, XHCI_XPORT_WHY_NOT_UAS, 0, 0, 0);
    RdcuEhciXportDecide(xport_device, NULL, 0, 1, 0, 1, 0, 0, &x);
    check_xport(&x, XHCI_XPORT_NONE, XHCI_XPORT_WHY_NOT_UAS, 0, 0, 0);
}

static void test_xport_ids(void)
{
    static const char hw[] =
        "USB\\VID_1234&PID_5678&REV_0100\0USB\\VID_1234&PID_5678\0";
    static const char hwmi[] =
        "USB\\VID_1234&PID_5678&REV_0100&MI_03\0USB\\VID_1234&PID_5678&MI_03\0";
    static const char uas[] =
        "USB\\Class_08&SubClass_06&Prot_62\0USB\\Class_08&SubClass_06\0USB\\Class_08\0";
    static const char bot[] =
        "USB\\Class_08&SubClass_06&Prot_50\0USB\\Class_08&SubClass_06\0USB\\Class_08\0";
    static const char *const instance[] = {
        "ABC123", "ABC123" XHCI_INSTANCE_BOT, "ABC123&03", "ABC123&03" XHCI_INSTANCE_BOT,
        "42", "42" XHCI_INSTANCE_BOT, "4203", "4203" XHCI_INSTANCE_BOT
    };
    XHCI_XPORT x;
    char out[256];
    const char *expected;
    ULONG used;
    ULONG n;
    ULONG choice;
    ULONG mi;
    ULONG i;

    for (choice = 0; choice < 3; choice++) {
        RdcuEhciXportDecide(xport_device, xport_dual, sizeof(xport_dual), 1, 0, 1, 0,
                            choice == 0 ? 0 : XHCI_XPORT_F_FORCE_BOT |
                            (choice == 2 ? XHCI_XPORT_F_BOT_OWN_ID : 0), &x);
        for (i = 0; i < 2; i++) {
            mi = i ? 3 : XHCI_XPORT_NO_MI;
            expected = i ? hwmi : hw;
            n = i ? sizeof(hwmi) : sizeof(hw);
            CHECK_EQ(XhciXportId(xport_device, &x, mi, XHCI_XPORT_ID_HARDWARE,
                                 out, sizeof(out), &used), XHCI_XPORT_OK, "hardware ids answered");
            CHECK_EQ(used, n, "hardware multi-string length including both final NULs");
            CHECK_EQ(memcmp(out, expected, n), 0, "exact hardware multi-string");
            expected = choice ? bot : uas;
            n = choice ? sizeof(bot) : sizeof(uas);
            CHECK_EQ(XhciXportId(xport_device, &x, mi, XHCI_XPORT_ID_COMPATIBLE,
                                 out, sizeof(out), &used), XHCI_XPORT_OK, "compatible ids answered");
            CHECK_EQ(used, n, "compatible multi-string length including both final NULs");
            CHECK_EQ(memcmp(out, expected, n), 0, "only the chosen transport's compatible ids");
            used = 99;
            CHECK_EQ(XhciXportId(xport_device, &x, mi, XHCI_XPORT_ID_DEVICE,
                                 out, sizeof(out), &used), XHCI_XPORT_NO_IDS, "ordinary device id left to bus");
            CHECK_EQ(used, 0, "no transport-specific device id");
        }
    }
    for (i = 0; i < 8; i++) {
        CHECK_EQ(XhciFuncInstanceId(i < 4 ? "ABC123" : NULL, 42,
                                    i & 2 ? 3 : XHCI_INSTANCE_NO_MI, i & 1,
                                    out, sizeof(out), &used), XHCI_FUNC_OK, "instance id answered");
        n = (ULONG)strlen(instance[i]) + 1;
        CHECK_EQ(used, n, "instance id length including NUL");
        CHECK_EQ(memcmp(out, instance[i], n), 0, "exact serial or port instance id and BOT suffix");
    }
}

static void test_fit_high(void)
{
    static const UCHAR super[] = {
        9, 2, 148, 0, 2, 1, 0, 0x80, 50,
        9, 4, 0, 0, 2, 8, 6, 0x50, 0,
        7, 5, 0x81, 2, 0, 4, 0, 6, 0x30, 3, 0, 0, 0,
        7, 5, 0x02, 2, 0, 4, 0, 6, 0x30, 3, 0, 0, 0,
        9, 4, 0, 1, 4, 8, 6, 0x62, 0,
        7, 5, 0x81, 2, 0, 4, 0, 6, 0x30, 3, 0, 0, 0,
        7, 5, 0x02, 2, 0, 4, 0, 6, 0x30, 3, 0, 0, 0,
        7, 5, 0x83, 2, 0, 4, 0, 6, 0x30, 3, 0, 0, 0,
        7, 5, 0x04, 2, 0, 4, 0, 6, 0x30, 3, 0, 0, 0,
        9, 4, 1, 0, 2, 3, 0, 0, 0,
        7, 5, 0x85, 3, 0, 4, 4, 6, 0x30, 0, 0, 0, 4,
        7, 5, 0x86, 1, 0, 4, 1, 6, 0x30, 0, 0, 0, 4,
        8, 0x31, 0, 0, 0, 4, 0, 0
    };
    static const UCHAR high[] = {
        9, 2, 92, 0, 2, 1, 0, 0x80, 50,
        9, 4, 0, 0, 2, 8, 6, 0x50, 0,
        7, 5, 0x81, 2, 0, 2, 0,
        7, 5, 0x02, 2, 0, 2, 0,
        9, 4, 0, 1, 4, 8, 6, 0x62, 0,
        7, 5, 0x81, 2, 0, 2, 0,
        7, 5, 0x02, 2, 0, 2, 0,
        7, 5, 0x83, 2, 0, 2, 0,
        7, 5, 0x04, 2, 0, 2, 0,
        9, 4, 1, 0, 2, 3, 0, 0, 0,
        7, 5, 0x85, 3, 0, 4, 4,
        7, 5, 0x86, 1, 0, 4, 1
    };
    UCHAR out[256];
    UCHAR untouched[256];
    UCHAR cfg[256];
    UCHAR list[8192];
    RDCU_EHCI_SEL before;
    RDCU_EHCI_SEL after;
    ULONG ln;
    ULONG i;
    ULONG len;
    ULONG fitted;

    CHECK_EQ(sizeof(super), 148, "SuperSpeed fixture length");
    CHECK_EQ(sizeof(high), 92, "High Speed fixture length");
    fitted = RdcuEhciFitHigh(super, sizeof(super), out, sizeof(out));
    CHECK_EQ(fitted, sizeof(high), "eight SS companions and one SSP companion removed");
    CHECK_EQ(memcmp(out, high, sizeof(high)), 0,
             "exact fitted bytes: bulk 512, interrupt and isochronous 1024, new total");
    for (i = 0; i < 2; i++) {
        ln = 0;
        sel_append(list, &ln, 0, (UCHAR)i, i ? 4 : 2);
        sel_append(list, &ln, 1, 0, 2);
        sel_term(list, &ln);
        CHECK_EQ(RdcuEhciSelectWalk(&before, super, sizeof(super), list, ln, SEL_FIXED, SEL_PIPEBYTES),
                 RDCU_EHCI_SEL_OK, "original selected with storage alternate and other interface");
        CHECK_EQ(RdcuEhciSelectWalk(&after, out, fitted, list, ln, SEL_FIXED, SEL_PIPEBYTES),
                 RDCU_EHCI_SEL_OK, "fitted descriptor accepts the same selection");
        CHECK_EQ(before.Count, 2, "two selected interfaces");
        CHECK_EQ(after.Count, before.Count, "same pair count after fitting");
        CHECK_EQ(memcmp(after.Pairs, before.Pairs, 4), 0, "same interface/alternate pairs");
        CHECK_EQ(after.Pairs[0], 0, "storage interface");
        CHECK_EQ(after.Pairs[1], i, "storage alternate");
        CHECK_EQ(after.Pairs[2], 1, "other interface");
        CHECK_EQ(after.Pairs[3], 0, "other alternate");
    }
    memset(untouched, 0xA5, sizeof(untouched));
    for (i = 0; i < 2; i++) {
        memcpy(cfg, xport_dual, 25);
        cfg[2] = 25; cfg[13] = 1;
        cfg[22] = i ? 64 : 0; cfg[23] = i ? 0 : 2;
        memset(out, 0xA5, sizeof(out));
        CHECK_EQ(RdcuEhciFitHigh(cfg, 25, out, sizeof(out)), 0, "bulk 512 or 64 alone: nothing fitted");
        CHECK_EQ(memcmp(out, untouched, sizeof(out)), 0, "nothing fitted leaves all Out untouched");
    }
    for (i = 0; i < 8; i++) {
        memcpy(cfg, super, sizeof(super));
        len = sizeof(super);
        switch (i) {
        case 0: len = 8; break;
        case 1: cfg[1] = 3; break;
        case 2: cfg[2]--; break;
        case 3: cfg[9] = 1; break;
        case 4: cfg[sizeof(super) - 8] = 9; break;
        case 5: break; /* capacity below Len */
        case 6: break; /* no input */
        case 7: break; /* no output */
        }
        memset(out, 0xA5, sizeof(out));
        CHECK_EQ(RdcuEhciFitHigh(i == 6 ? NULL : cfg, len, i == 7 ? NULL : out,
                                 i == 5 ? len - 1 : sizeof(out)), 0, "unfittable input answered 0");
        CHECK_EQ(memcmp(out, untouched, sizeof(out)), 0, "unfittable input leaves Out untouched");
    }
}

/* Only the fields used by the staged control routes are needed. The two
   URBs share the transfer-buffer fields as they do in the USB headers. */
typedef ULONG USBD_STATUS;
typedef LONG NTSTATUS;
typedef PVOID PMDL, PIRP;
#define USB_REQ_GET_DESCRIPTOR 6
#define USB_DT_CONFIG 2
#define URB_FUNCTION_CONTROL_TRANSFER 0x0008
#define URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE 0x000B
#define URB_FUNCTION_GET_DESCRIPTOR_FROM_ENDPOINT 0x0024
#define URB_FUNCTION_GET_DESCRIPTOR_FROM_INTERFACE 0x0028
#define USBD_TRANSFER_DIRECTION_IN 1
#define USBD_STATUS_SUCCESS 0
#define USBD_STATUS_PENDING 0x40000000UL
#define USBD_STATUS_INVALID_PARAMETER 0x80000300UL
#define USBD_STATUS_INVALID_PIPE_HANDLE 0x80000600UL
#define USBD_STATUS_INSUFFICIENT_RESOURCES 0x80000100UL
#define RtlCopyMemory memcpy
#define ExFreePool free

struct _URB_HEADER {
    USHORT Function;
    USBD_STATUS Status;
};

#define CONTROL_FIELDS \
    struct _URB_HEADER Header; \
    PVOID PipeHandle; \
    ULONG TransferFlags; \
    ULONG TransferBufferLength; \
    PVOID TransferBuffer; \
    PMDL TransferBufferMDL

typedef union {
    struct _URB_HEADER UrbHeader;
    struct _URB_CONTROL_TRANSFER {
        CONTROL_FIELDS;
        UCHAR SetupPacket[8];
    } UrbControlTransfer;
    struct _URB_CONTROL_DESCRIPTOR_REQUEST {
        CONTROL_FIELDS;
        UCHAR DescriptorType, Index;
        USHORT LanguageId;
    } UrbControlDescriptorRequest;
} URB, *PURB;

#undef CONTROL_FIELDS

typedef struct {
    UCHAR ConfigIndex, ConfigValue, CfgChosen;
} UD_TEST_DEVICE;

typedef struct {
    UD_TEST_DEVICE *Dev;
    BOOLEAN Whole;
    UCHAR ConfigValue;
    UCHAR *Cfg, *DevCfg;
    ULONG CfgLen, DevCfgLen;
    XHCI_FUNC Fn;
} UD_FUNC;

typedef struct {
    BOOLEAN Ctl, In;
    ULONG Len;
    PVOID Client;
    UCHAR Setup[8];
} UD_REQ;

static unsigned queued_controls;

static UCHAR *ClientBuffer(PVOID buf, PMDL mdl)
{
    return mdl == NULL ? (UCHAR *)buf : NULL;
}

static NTSTATUS Fail(PIRP irp, PURB urb, USBD_STATUS status)
{
    (void)irp;
    urb->UrbHeader.Status = status;
    return -1;
}

static NTSTATUS Succeed(PIRP irp, PURB urb)
{
    (void)irp;
    urb->UrbHeader.Status = USBD_STATUS_SUCCESS;
    return 0;
}

static UD_REQ *NewReq(UD_FUNC *f, PIRP irp, PURB urb, ULONG iso)
{
    (void)f;
    (void)irp;
    (void)urb;
    (void)iso;
    return (UD_REQ *)malloc(sizeof(UD_REQ));
}

static NTSTATUS Queue(UD_REQ *req)
{
    queued_controls++;
    free(req);
    return 0x103; /* STATUS_PENDING */
}

static PVOID PipeOf(UD_FUNC *f, PVOID handle)
{
    (void)f;
    (void)handle;
    return NULL;
}

#include "ehci_usbdi_control.h"

static void check_config_urb(UD_FUNC *f, USHORT function, UCHAR request_type, UCHAR index,
                             UCHAR requested, const UCHAR *expected, ULONG length, const char *what)
{
    URB urb;
    UCHAR buf[64], untouched[64];
    NTSTATUS status;

    memset(&urb, 0, sizeof(urb));
    memset(untouched, 0xCC, sizeof(untouched));
    memcpy(buf, untouched, sizeof(buf));
    urb.UrbHeader.Function = function;
    if (function == URB_FUNCTION_CONTROL_TRANSFER) {
        urb.UrbControlTransfer.TransferBuffer = buf;
        urb.UrbControlTransfer.TransferBufferLength = requested;
        urb.UrbControlTransfer.SetupPacket[0] = request_type;
        urb.UrbControlTransfer.SetupPacket[1] = USB_REQ_GET_DESCRIPTOR;
        urb.UrbControlTransfer.SetupPacket[2] = index;
        urb.UrbControlTransfer.SetupPacket[3] = USB_DT_CONFIG;
        urb.UrbControlTransfer.SetupPacket[6] = requested;
    } else {
        urb.UrbControlDescriptorRequest.TransferBuffer = buf;
        urb.UrbControlDescriptorRequest.TransferBufferLength = requested;
        urb.UrbControlDescriptorRequest.DescriptorType = USB_DT_CONFIG;
        urb.UrbControlDescriptorRequest.Index = index;
    }
    queued_controls = 0;
    status = Urb(f, NULL, &urb);
    if (expected == NULL) {
        CHECK_EQ(status, 0x103, what);
        CHECK_EQ(queued_controls, 1, "configuration request reaches the device queue");
        CHECK_EQ(urb.UrbControlTransfer.TransferBufferLength, requested, "queued configuration length");
    } else {
        CHECK_EQ(status, 0, what);
        CHECK_EQ(queued_controls, 0, "configuration request answered inline");
        CHECK_EQ(urb.UrbHeader.Status, USBD_STATUS_SUCCESS, "configuration URB succeeds");
        CHECK_EQ(urb.UrbControlTransfer.TransferBufferLength, length, "cached configuration length");
        CHECK_EQ(memcmp(buf, expected, length), 0, "cached configuration bytes");
    }
    CHECK_EQ(memcmp(buf + length, untouched + length, sizeof(buf) - length), 0,
             "configuration request leaves bytes beyond the inline answer untouched");
}

static void test_usbdi_config_descriptor(void)
{
    UCHAR filtered[] = {
        9, USB_DT_CONFIG, 18, 0, 1, 2, 0, 0x80, 50,
        9, 4, 3, 0, 0, 1, 1, 0, 0
    };
    UCHAR whole[] = {
        9, USB_DT_CONFIG, 27, 0, 2, 2, 0, 0x80, 50,
        9, 4, 0, 0, 0, 3, 0, 0, 0,
        9, 4, 3, 0, 0, 1, 1, 0, 0
    };
    UD_TEST_DEVICE dev;
    UD_FUNC f;

    memset(&f, 0, sizeof(f));
    memset(&dev, 0, sizeof(dev));
    dev.ConfigIndex = 1;
    dev.ConfigValue = 2;
    f.Dev = &dev;
    f.ConfigValue = dev.ConfigValue;
    f.Cfg = filtered;
    f.CfgLen = sizeof(filtered);
    f.DevCfg = whole;
    f.DevCfgLen = sizeof(whole);
    f.Fn.InterfaceMask = 1UL << 3;
    check_config_urb(&f, URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE, 0, 0, 64, filtered,
                     sizeof(filtered), "split function answers GET_DESCRIPTOR_FROM_DEVICE");
    check_config_urb(&f, URB_FUNCTION_CONTROL_TRANSFER, 0x80, 0, 64, filtered,
                     sizeof(filtered), "split function answers raw GET_DESCRIPTOR");
    check_config_urb(&f, URB_FUNCTION_GET_DESCRIPTOR_FROM_INTERFACE, 0, 0, 64, NULL,
                     0, "split function forwards an interface-recipient descriptor request");
    check_config_urb(&f, URB_FUNCTION_CONTROL_TRANSFER, 0xC0, 0, 64, NULL,
                     0, "split function forwards a vendor request with configuration wValue");
    check_config_urb(&f, URB_FUNCTION_CONTROL_TRANSFER, 0x80, 0, 9, filtered,
                     9, "split function answers a nine-byte configuration read");
    check_config_urb(&f, URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE, 0, 1, 64, NULL,
                     0, "split function forwards a nonzero configuration index");
    f.Cfg = NULL;
    f.CfgLen = 0;
    check_config_urb(&f, URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE, 0, 0, 64, NULL,
                     0, "split function forwards when it has no filtered copy");

    f.Whole = TRUE;
    check_config_urb(&f, URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE, 0, 0, 64, whole,
                     sizeof(whole), "whole device serves the chosen configuration at index zero");
    check_config_urb(&f, URB_FUNCTION_CONTROL_TRANSFER, 0x80, 0, 64, whole,
                     sizeof(whole), "whole device serves a raw request for index zero");
    check_config_urb(&f, URB_FUNCTION_CONTROL_TRANSFER, 0x80, 0, 9, whole,
                     9, "whole device answers a nine-byte configuration read");
    dev.ConfigIndex = 0;
    check_config_urb(&f, URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE, 0, 0, 64, NULL,
                     0, "whole device forwards when the enumeration index is already zero");

    dev.ConfigIndex = 1;
    dev.CfgChosen = 1;
    check_config_urb(&f, URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE, 0, 0, 64, whole,
                     sizeof(whole), "whole device serves the copy after selection of the enumeration value");
    dev.ConfigValue = 1;
    check_config_urb(&f, URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE, 0, 0, 64, NULL,
                     0, "whole device forwards after another configuration is selected");
    dev.ConfigValue = f.ConfigValue;
    check_config_urb(&f, URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE, 0, 0, 64, whole,
                     sizeof(whole), "whole device serves the copy after returning to the enumeration value");

    dev.CfgChosen = 0;
    dev.ConfigValue = 0;
    check_config_urb(&f, URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE, 0, 0, 64, NULL,
                     0, "whole device forwards after unconfigure without CfgChosen");
}

#include "test_ehci_hubread.h"
#include "test_ehci_callers.h"

/* Supply the two registry keys through the same callback the kernel uses. */
typedef wchar_t WCHAR;
typedef WCHAR *PWSTR;
typedef const WCHAR *PCWSTR;
typedef void *HANDLE;
typedef struct {
    NTSTATUS (NTAPI *QueryRoutine)(PWSTR, ULONG, PVOID, ULONG, PVOID, PVOID);
    ULONG Flags;
    PWSTR Name;
    PVOID EntryContext;
} RTL_QUERY_REGISTRY_TABLE;

#define REG_NONE 0
#define REG_SZ 1
#define REG_BINARY 3
#define REG_DWORD 4
#define RTL_REGISTRY_SERVICES 1
#define RTL_REGISTRY_HANDLE 0x40000000UL
#define RTL_QUERY_REGISTRY_REQUIRED 4
#define RTL_QUERY_REGISTRY_NOEXPAND 16
#define PLUGPLAY_REGKEY_DRIVER 2
#define KEY_READ 0x20019UL

typedef struct {
    ULONG Type;
    ULONG Number;
} CONFIG_VALUE;

static CONFIG_VALUE DriverMode, MachineMode;
static int DriverKeyOpen;

static NTSTATUS IoOpenDeviceRegistryKey(PDEVICE_OBJECT pdo, ULONG which, ULONG access, HANDLE *key)
{
    CHECK(pdo == &CaseDevice && which == PLUGPLAY_REGKEY_DRIVER && access == KEY_READ &&
          !DriverKeyOpen, "open the controller's driver key once");
    DriverKeyOpen = TRUE;
    *key = &DriverMode;
    return STATUS_SUCCESS;
}

static void ZwClose(HANDLE key)
{
    CHECK(key == &DriverMode && DriverKeyOpen, "close the controller's driver key");
    DriverKeyOpen = FALSE;
}

static NTSTATUS RtlQueryRegistryValues(ULONG relative, PWSTR path, RTL_QUERY_REGISTRY_TABLE *table,
                                      PVOID context, PVOID environment)
{
    CONFIG_VALUE *value;
    WCHAR string[] = L"1";

    CHECK(environment == NULL && table[1].QueryRoutine == NULL &&
          table[0].Flags == (RTL_QUERY_REGISTRY_REQUIRED | RTL_QUERY_REGISTRY_NOEXPAND),
          "look up one named value without expanding it");
    if (relative == RTL_REGISTRY_HANDLE) {
        CHECK((HANDLE)path == &DriverMode && DriverKeyOpen, "query the open driver key");
        value = &DriverMode;
    } else {
        CHECK(relative == RTL_REGISTRY_SERVICES && wcscmp(path, L"RdcUsb") == 0,
              "query the machine-wide RdcUsb key");
        value = &MachineMode;
    }
    if (wcscmp(table[0].Name, L"RdcUsbInterruptMode") != 0 || value->Type == REG_NONE) {
        return STATUS_UNSUCCESSFUL;
    }
    if (value->Type == REG_SZ) {
        return table[0].QueryRoutine(table[0].Name, REG_SZ, string, sizeof(string),
                                     context, table[0].EntryContext);
    }
    return table[0].QueryRoutine(table[0].Name, value->Type, &value->Number,
                                 sizeof(value->Number), context, table[0].EntryContext);
}

#define UsbMemSet memset
#define OS_ASSERT(name, condition) typedef char name[(condition) ? 1 : -1]
#include "test_ehci_config.inc"
#undef OS_ASSERT
#undef UsbMemSet

static void test_interrupt_mode_registry(void)
{
    static const struct {
        CONFIG_VALUE Driver, Machine;
        ULONG Ohci, Ehci;
        const char *What;
    } cases[] = {
        { { REG_DWORD, 2 }, { REG_DWORD, 1 }, RDCU_IRQ_NONE, RDCU_IRQ_NONE,
          "driver mode 2 overrides machine-wide mode 1" },
        { { REG_DWORD, 3 }, { REG_DWORD, 1 }, RDCU_IRQ_LINE, RDCU_IRQ_LINE,
          "driver mode 3 selects automatic even with a machine-wide override" },
        { { REG_SZ, 0 }, { REG_DWORD, 2 }, RDCU_IRQ_NONE, RDCU_IRQ_NONE,
          "a driver string falls through to machine-wide mode 2" },
        { { REG_NONE, 0 }, { REG_NONE, 0 }, RDCU_IRQ_LINE, RDCU_IRQ_LINE,
          "a value absent from both keys selects automatic" }
    };
    unsigned int i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        DriverMode = cases[i].Driver;
        MachineMode = cases[i].Machine;
        RdcuEhciOsReadConfig(&CaseDevice);
        CHECK(!DriverKeyOpen && RdcuEhciOsIrqPreference(RDCU_EHCI_HC_OHCI) == cases[i].Ohci &&
              RdcuEhciOsIrqPreference(RDCU_EHCI_HC_EHCI) == cases[i].Ehci, cases[i].What);
    }
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_xport_flags();
    test_xport_decide();
    test_xport_ids();
    test_fit_high();
    test_window_probe();
    test_ehci_window();
    test_take_over_wait();
    test_owned();
    test_hidden();
    test_clock();
    test_table();
    test_find();
    test_smbus();
    test_node_ids();
    test_parent_kind();
    test_node_deletable();
    test_root_hub_drop();
    test_dirty();
    test_pass_end();
    test_queue_cancel();
    test_usbdi_config_descriptor();
    test_link_move();
    test_split();
    test_dormant_keep();
    test_dormant_found();
    test_hub_keep();
    test_same_place();
    test_hub_same_instance();
    test_cfg_walk();
    test_select_walk();
    test_ghost_urb();
    test_same_device();
    test_dormant_start();
    test_sleep_dstate();
    test_power_action();
    test_start_next();
    test_s5_held();
    test_suspend_plan();
    test_resume_plan();
    test_wake_gate();
    test_header();
    test_restart_step();
    test_pmcap();
    test_settings();
    test_interrupts();
    test_irq_watch_line();
    test_irq_stale();
    test_system_own();
    test_hc_window();
    test_hc_owned();
    test_port_window();
    test_packed_port_window();
    test_pick_window();
    test_hc_type();
    test_table_kinds();
    test_find_hc();
    test_header_kind();
    test_hand_back_hc();
    test_root_type();
    test_settings_ohci();
    test_door_route();
    test_door_name();
    test_door_format();
    test_door_node_info();
    test_door_conn_info();
    test_door_conn_attr();
    test_door_caps();
    test_door_desc();
    test_door_fwd();
    test_door_gate();
    test_door_remove();
    test_quiet_pace_wiring();
    test_core43_host_wiring();
    test_irq_watch_order();
    test_irq_power_order();
    test_door_init_platform();
    test_plat_side();
    test_contract_host();
    test_gate();
    test_gate_progress();
    test_gate_wait();
    test_event_wait();
    test_gate_wait_bound();
    test_hub_read();
    test_gate_callers();
    test_quiet_callers();
    test_interrupt_mode_registry();
    test_start_interrupt_caps();
    test_forced_line_start();
    test_watchdog_delivery();
    test_passive_poll_in_dx();
    test_final_mask();
    test_dx_line_policy();
    test_dx_forward_and_return();
    test_retained_dx_line();
    test_dx_header_restore();
    test_missing_start_header();
    test_tree_pdo_callers();
    printf("test_ehci: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
