/*
 * test_usbid.c - the class triple of a whole CDC device's compatible ids
 * (src/wdm/rdcu_usbid.c; design record 0251): on the NT family a device
 * of class 02 takes its first interface's triple, as Windows' hub on 2000
 * and XP named QEMU's usb-net; every other class, every device on 98 SE
 * and ME, and every incomplete or inconsistent descriptor keeps the
 * drivers' base ids.
 *
 * Three parts. The rule: usb-net (RNDIS at index 0, two configurations),
 * an RNDIS gadget of one configuration, ECM first, CDC ACM boards, on NT
 * and on 9x. The other classes: 00, FF, E0, EF, 09, 08, 03, 01 and 0A
 * devices, vendor FF over HID, single-interface EF/02/01, a multi-TT hub
 * and a class-00 composite, all base. The malformed: zero
 * configurations, a header alone, wTotalLength below the header, an
 * overlong header, wTotalLength past the bytes read, a chain that does not
 * end at wTotalLength, a zero bLength, a header of another type, fewer
 * than 9 bytes, no interface or a short one, a device descriptor that is
 * not one, NULL arguments. The sites: rdcu_hcd_pdo.c and usbdi.c read from
 * the suite's stage (..\wdm, ..\ehci; tests\run-host-tests.ps1) with
 * comments and white space taken out: each base rule kept as it was,
 * USB\COMPOSITE on NT for one configuration alone, the CDC triple
 * applied after the base rule at the compatible-id query alone, on the NT
 * family alone.
 *
 * C89, the host build's dialect. A test of this repository's own.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../wdm/rdcu_usbid.h"
#include "test_harness.h"

/* ------------------------------------------------------------------ */
/* Fixtures                                                             */
/* ------------------------------------------------------------------ */

/* An 18-byte device descriptor: class, subclass, protocol, VID, PID and
   bNumConfigurations. */
static void dev(UCHAR *d, UCHAR c, UCHAR s, UCHAR p, UCHAR configs)
{
    static const UCHAR base[18] = {
        18, 1, 0x00, 0x02, 0, 0, 0, 64, 0x25, 0x05, 0xA2, 0xA4, 0x00, 0x01,
        1, 2, 3, 1
    };

    memcpy(d, base, 18);
    d[4] = c;
    d[5] = s;
    d[6] = p;
    d[17] = configs;
}

/* A configuration written descriptor by descriptor. */
typedef struct {
    UCHAR B[256];
    ULONG N;
} CFG;

static void cfg_begin(CFG *c, UCHAR interfaces)
{
    static const UCHAR head[9] = { 9, 2, 0, 0, 0, 1, 0, 0x80, 50 };

    memcpy(c->B, head, 9);
    c->B[4] = interfaces;
    c->N = 9;
}

static void cfg_put(CFG *c, const UCHAR *d, ULONG n)
{
    memcpy(c->B + c->N, d, n);
    c->N += n;
    c->B[2] = (UCHAR)(c->N & 0xFF);
    c->B[3] = (UCHAR)(c->N >> 8);
}

static void cfg_if(CFG *c, UCHAR num, UCHAR alt, UCHAR cls, UCHAR sub,
                   UCHAR prot)
{
    UCHAR d[9];

    d[0] = 9;
    d[1] = 4;
    d[2] = num;
    d[3] = alt;
    d[4] = 1;
    d[5] = cls;
    d[6] = sub;
    d[7] = prot;
    d[8] = 0;
    cfg_put(c, d, 9);
}

static void cfg_iad(CFG *c, UCHAR first, UCHAR count, UCHAR cls, UCHAR sub,
                    UCHAR prot)
{
    UCHAR d[8];

    d[0] = 8;
    d[1] = 0x0B;
    d[2] = first;
    d[3] = count;
    d[4] = cls;
    d[5] = sub;
    d[6] = prot;
    d[7] = 0;
    cfg_put(c, d, 8);
}

/* A class-specific descriptor (CS_INTERFACE header) and an endpoint. */
static void cfg_cs(CFG *c)
{
    static const UCHAR d[5] = { 5, 0x24, 0x00, 0x10, 0x01 };

    cfg_put(c, d, 5);
}

static void cfg_ep(CFG *c, UCHAR addr)
{
    UCHAR d[7] = { 7, 5, 0, 2, 0x40, 0, 0 };

    d[2] = addr;
    cfg_put(c, d, 7);
}

/* ------------------------------------------------------------------ */
/* Checks                                                               */
/* ------------------------------------------------------------------ */

/* The unit's answer and, for RDCU_USBID_CDC, the triple; `want` NULL for
   RDCU_USBID_BASE, whose triple must stay untouched. */
static void want_cdc(ULONG nt, const UCHAR *d, const CFG *c, ULONG length,
                     const UCHAR *want, const char *what, int line)
{
    UCHAR t[3];
    ULONG r;

    t[0] = 0xA5;
    t[1] = 0xA5;
    t[2] = 0xA5;
    r = RdcuUsbIdCdc(nt, d, c != NULL ? c->B : NULL, length, t);
    check_eq_impl(r, want != NULL ? RDCU_USBID_CDC : RDCU_USBID_BASE, what,
                  __FILE__, line);
    if (want != NULL) {
        check_impl(t[0] == want[0] && t[1] == want[1] && t[2] == want[2],
                   what, __FILE__, line);
    } else {
        check_impl(t[0] == 0xA5 && t[1] == 0xA5 && t[2] == 0xA5, what,
                   __FILE__, line);
    }
}

#define CDC(nt, d, c, w, what) want_cdc(nt, d, c, (c)->N, w, what, __LINE__)
#define CDCN(nt, d, c, n, w, what) want_cdc(nt, d, c, n, w, what, __LINE__)

static const UCHAR RNDIS[3] = { 0x02, 0x02, 0xFF };
static const UCHAR ACM[3] = { 0x02, 0x02, 0x01 };

/* QEMU's usb-net: device 02/00/00, two configurations, RNDIS (02/02/FF and
   0A/00/00) at index 0 - the device the 2000 and XP readings saw matched
   by USB\Class_02&SubClass_02[&Prot_FF] through Windows' hub. */
static void usb_net(UCHAR *d, CFG *c)
{
    dev(d, 0x02, 0x00, 0x00, 2);
    cfg_begin(c, 2);
    cfg_if(c, 0, 0, 0x02, 0x02, 0xFF);
    cfg_cs(c);
    cfg_ep(c, 0x81);
    cfg_if(c, 1, 0, 0x0A, 0x00, 0x00);
    cfg_ep(c, 0x82);
    cfg_ep(c, 0x02);
}

static void test_cdc(void)
{
    UCHAR d[18];
    CFG c;

    usb_net(d, &c);
    CDC(1, d, &c, RNDIS, "usb-net on NT: its RNDIS interface");
    CDC(0, d, &c, NULL, "usb-net on 98 SE and ME: the base ids");

    /* One configuration (the Linux gadget's RNDIS form): the same. */
    d[17] = 1;
    CDC(1, d, &c, RNDIS, "RNDIS gadget, one configuration");

    /* ECM first under the same ids: its control interface. */
    dev(d, 0x02, 0x00, 0x00, 2);
    cfg_begin(&c, 2);
    cfg_if(&c, 0, 0, 0x02, 0x06, 0x00);
    cfg_cs(&c);
    cfg_if(&c, 1, 0, 0x0A, 0x00, 0x00);
    cfg_if(&c, 1, 1, 0x0A, 0x00, 0x00);
    {
        static const UCHAR ecm[3] = { 0x02, 0x06, 0x00 };
        CDC(1, d, &c, ecm, "ECM first: its control interface");
    }

    /* CDC ACM boards, device 02/00/00 and 02/02/00. */
    cfg_begin(&c, 2);
    cfg_if(&c, 0, 0, 0x02, 0x02, 0x01);
    cfg_cs(&c);
    cfg_ep(&c, 0x83);
    cfg_if(&c, 1, 0, 0x0A, 0x00, 0x00);
    dev(d, 0x02, 0x00, 0x00, 1);
    CDC(1, d, &c, ACM, "ACM 02/00/00");
    dev(d, 0x02, 0x02, 0x00, 1);
    CDC(1, d, &c, ACM, "ACM 02/02/00");
    CDC(0, d, &c, NULL, "ACM on 9x: the base ids");

    /* The first interface descriptor whatever its number: interface 1
       first, of class 02. */
    dev(d, 0x02, 0x00, 0x00, 1);
    cfg_begin(&c, 2);
    cfg_if(&c, 1, 0, 0x02, 0x02, 0x01);
    cfg_if(&c, 0, 0, 0x0A, 0x00, 0x00);
    CDC(1, d, &c, ACM, "first descriptor, not interface 0");

    /* A data interface first: base. */
    cfg_begin(&c, 2);
    cfg_if(&c, 1, 0, 0x0A, 0x00, 0x00);
    cfg_if(&c, 0, 0, 0x02, 0x02, 0x01);
    CDC(1, d, &c, NULL, "a data interface first: base");

    /* rdcuehci.sys with RdcUsbVendorConfig: ECM at index 0, the vendor
       configuration at index 1 active, and that one passed (what the
       device's driver sees as index 0): base, not Class_FF. */
    dev(d, 0x02, 0x00, 0x00, 2);
    cfg_begin(&c, 1);
    cfg_if(&c, 0, 0, 0xFF, 0xFF, 0x00);
    cfg_ep(&c, 0x81);
    cfg_ep(&c, 0x02);
    CDC(1, d, &c, NULL, "vendor configuration active over ECM at index 0");
    /* ...and the same device with index 0 itself active: ECM's ids. */
    cfg_begin(&c, 2);
    cfg_if(&c, 0, 0, 0x02, 0x06, 0x00);
    cfg_cs(&c);
    cfg_if(&c, 1, 0, 0x0A, 0x00, 0x00);
    cfg_if(&c, 1, 1, 0x0A, 0x00, 0x00);
    {
        static const UCHAR ecm[3] = { 0x02, 0x06, 0x00 };
        CDC(1, d, &c, ecm, "ECM at index 0 active");
    }
}

/* Every other class keeps the drivers' base ids: no reading of Windows'
   hub with a differing triple is held for them. */
static void test_other_classes(void)
{
    UCHAR d[18];
    CFG c;
    static const UCHAR cls[] = { 0x00, 0xFF, 0xE0, 0xEF, 0x09, 0x08, 0x03,
                                 0x01, 0x0A };
    ULONG i;

    cfg_begin(&c, 1);
    cfg_if(&c, 0, 0, 0x02, 0x02, 0xFF);
    for (i = 0; i < sizeof(cls); i++) {
        dev(d, cls[i], 0x02, 0x01, 1);
        CDC(1, d, &c, NULL, "a class other than 02: the base ids");
    }
    /* Vendor FF over a HID interface, single-interface EF/02/01, a
       multi-TT hub, a class-00 composite: all base. */
    dev(d, 0xFF, 0x00, 0x00, 1);
    cfg_begin(&c, 1);
    cfg_if(&c, 0, 0, 0x03, 0x01, 0x01);
    CDC(1, d, &c, NULL, "vendor FF over HID: base");
    dev(d, 0xEF, 0x02, 0x01, 1);
    cfg_begin(&c, 1);
    cfg_iad(&c, 0, 1, 0x0E, 0x03, 0x00);
    cfg_if(&c, 0, 0, 0x0E, 0x01, 0x00);
    CDC(1, d, &c, NULL, "EF/02/01 with one interface: base");
    dev(d, 0x09, 0x00, 0x02, 1);
    cfg_begin(&c, 1);
    cfg_if(&c, 0, 0, 0x09, 0x00, 0x01);
    cfg_if(&c, 0, 1, 0x09, 0x00, 0x02);
    CDC(1, d, &c, NULL, "multi-TT hub: base");
    dev(d, 0x00, 0x00, 0x00, 1);
    cfg_begin(&c, 2);
    cfg_if(&c, 0, 0, 0x03, 0x01, 0x01);
    cfg_if(&c, 1, 0, 0x03, 0x01, 0x02);
    CDC(1, d, &c, NULL, "class-00 composite: base");
}

/* Incomplete or inconsistent data keeps the base ids. */
static void test_malformed(void)
{
    UCHAR d[18];
    CFG c;

    usb_net(d, &c);
    CDC(1, d, &c, RNDIS, "sound again");

    /* zero configurations */
    d[17] = 0;
    CDC(1, d, &c, NULL, "bNumConfigurations 0");
    d[17] = 2;

    /* a header alone, advertising two interfaces */
    {
        CFG h;
        cfg_begin(&h, 2);
        h.B[2] = 9;
        h.B[3] = 0;
        h.N = 9;
        CDC(1, d, &h, NULL, "header-only, two interfaces");
    }

    /* wTotalLength below the header's bLength */
    c.B[2] = 8;
    c.B[3] = 0;
    CDC(1, d, &c, NULL, "wTotalLength < bLength");
    c.B[2] = (UCHAR)(c.N & 0xFF);
    c.B[3] = (UCHAR)(c.N >> 8);

    /* an overlong header: bLength past the bytes read and wTotalLength */
    c.B[0] = 200;
    CDC(1, d, &c, NULL, "overlong header");
    c.B[0] = 9;
    CDC(1, d, &c, RNDIS, "header mended");

    /* wTotalLength past the bytes read */
    CDCN(1, d, &c, c.N - 1, NULL, "wTotalLength past the bytes read");

    /* a chain that does not end at wTotalLength */
    c.B[2] = (UCHAR)((c.N - 3) & 0xFF);
    CDC(1, d, &c, NULL, "the last descriptor runs past wTotalLength");
    c.B[2] = (UCHAR)(c.N & 0xFF);

    /* a zero bLength in the chain */
    c.B[9 + 9] = 0;
    CDC(1, d, &c, NULL, "bLength 0 in the chain");
    c.B[9 + 9] = 5;
    CDC(1, d, &c, RNDIS, "chain mended");

    /* a header that is not a configuration descriptor */
    c.B[1] = 4;
    CDC(1, d, &c, NULL, "header type 4");
    c.B[1] = 2;

    /* fewer than 9 bytes read */
    CDCN(1, d, &c, 8, NULL, "8 bytes read");

    /* no interface descriptor; an 8-byte one is not taken */
    {
        CFG n;
        static const UCHAR shortif[8] = { 8, 4, 0, 0, 1, 0x02, 0x02, 0xFF };
        cfg_begin(&n, 1);
        cfg_cs(&n);
        CDC(1, d, &n, NULL, "no interface");
        cfg_put(&n, shortif, 8);
        CDC(1, d, &n, NULL, "an 8-byte interface is not taken");
    }

    /* a short interface descriptor before a valid one: base, not the
       valid one */
    {
        CFG n;
        static const UCHAR shortif[8] = { 8, 4, 0, 0, 1, 0x03, 0x00, 0x00 };
        cfg_begin(&n, 1);
        cfg_put(&n, shortif, 8);
        cfg_if(&n, 0, 0, 0x02, 0x02, 0xFF);
        CDC(1, d, &n, NULL, "a short interface before a valid one");
    }

    /* bNumInterfaces against the distinct interface numbers */
    {
        CFG n;
        cfg_begin(&n, 3);
        cfg_if(&n, 0, 0, 0x02, 0x02, 0xFF);
        cfg_if(&n, 1, 0, 0x0A, 0x00, 0x00);
        CDC(1, d, &n, NULL, "header advertises a missing interface");
        n.B[4] = 1;
        CDC(1, d, &n, NULL, "header advertises fewer interfaces");
        n.B[4] = 2;
        CDC(1, d, &n, RNDIS, "two interfaces, two advertised");
        cfg_if(&n, 1, 1, 0x0A, 0x00, 0x00);
        CDC(1, d, &n, RNDIS, "an alternate setting is not an interface");
        cfg_begin(&n, 1);
        cfg_if(&n, 32, 0, 0x02, 0x02, 0xFF);
        CDC(1, d, &n, NULL, "interface number 32");
        /* two alternate-0 descriptors of one interface (XhciFuncSplit's
           malformed): base, the triple untouched */
        cfg_begin(&n, 1);
        cfg_if(&n, 0, 0, 0x02, 0x02, 0xFF);
        cfg_if(&n, 0, 0, 0x02, 0x02, 0xFF);
        CDC(1, d, &n, NULL, "two alternate-0 descriptors of interface 0");
        cfg_begin(&n, 1);
        cfg_if(&n, 0, 0, 0x02, 0x02, 0xFF);
        cfg_if(&n, 0, 1, 0x02, 0x02, 0xFF);
        CDC(1, d, &n, RNDIS, "alternate 1 beside alternate 0");
    }

    /* a device descriptor that is not one */
    d[0] = 17;
    CDC(1, d, &c, NULL, "device bLength 17");
    d[0] = 18;
    d[1] = 2;
    CDC(1, d, &c, NULL, "device type 2");
    d[1] = 1;

    /* NULL arguments */
    CHECK_EQ(RdcuUsbIdCdc(1, NULL, c.B, c.N, d), RDCU_USBID_BASE,
             "NULL device");
    CHECK_EQ(RdcuUsbIdCdc(1, d, NULL, c.N, d), RDCU_USBID_BASE,
             "NULL config");
    CHECK_EQ(RdcuUsbIdCdc(1, d, c.B, c.N, NULL), RDCU_USBID_BASE,
             "NULL triple");
}

/* rdcuehci.sys's USB\COMPOSITE: on NT only with one configuration; on
   98 SE, ME and an unsure system (RdcuPlatIsNt answers 0) as the base. */
static void test_composite_ids(void)
{
    ULONG nt;
    ULONG n;

    for (nt = 0; nt < 2; nt++) {
        for (n = 0; n < 3; n++) {
            CHECK_EQ(RdcuUsbIdCompositeIds(nt, 0, n), 0,
                     "not composite: never USB\\COMPOSITE");
        }
    }
    CHECK_EQ(RdcuUsbIdCompositeIds(1, 1, 0), 0, "NT, 0 configurations");
    CHECK_EQ(RdcuUsbIdCompositeIds(1, 1, 1), 1, "NT, 1 configuration");
    CHECK_EQ(RdcuUsbIdCompositeIds(1, 1, 2), 0, "NT, 2 configurations");
    CHECK_EQ(RdcuUsbIdCompositeIds(0, 1, 0), 1, "9x or unsure, 0: base");
    CHECK_EQ(RdcuUsbIdCompositeIds(0, 1, 1), 1, "9x or unsure, 1: base");
    CHECK_EQ(RdcuUsbIdCompositeIds(0, 1, 2), 1, "9x or unsure, 2: base");
}

/* ------------------------------------------------------------------ */
/* The sites                                                            */
/* ------------------------------------------------------------------ */

/* The file's bytes with block and line comments, spaces, tabs, CRs and LFs
   taken out, NUL-ended, a string literal's bytes kept as they are; NULL
   when it cannot be read (test_isofill.c's reader). */
static char *slurp_code(const char *path)
{
    FILE *f = fopen(path, "rb");
    char *raw;
    char *b;
    long n;
    size_t got;
    size_t i;
    size_t o = 0;
    int in_str = 0;

    if (f == NULL) {
        return NULL;
    }
    fseek(f, 0L, SEEK_END);
    n = ftell(f);
    if (n < 0) {
        fclose(f);
        return NULL;
    }
    fseek(f, 0L, SEEK_SET);
    raw = (char *)malloc((size_t)n + 1);
    b = (char *)malloc((size_t)n + 1);
    if (raw == NULL || b == NULL) {
        free(raw);
        free(b);
        fclose(f);
        return NULL;
    }
    got = fread(raw, 1, (size_t)n, f);
    raw[got] = '\0';
    fclose(f);
    for (i = 0; i < got; i++) {
        char c = raw[i];

        if (in_str) {
            b[o++] = c;
            if (c == '\\' && i + 1 < got) {
                b[o++] = raw[++i];
            } else if (c == '"') {
                in_str = 0;
            }
            continue;
        }
        if (c == '"') {
            in_str = 1;
            b[o++] = c;
            continue;
        }
        if (c == '/' && i + 1 < got && raw[i + 1] == '*') {
            i += 2;
            while (i + 1 < got && !(raw[i] == '*' && raw[i + 1] == '/')) {
                i++;
            }
            i++;
            continue;
        }
        if (c == '/' && i + 1 < got && raw[i + 1] == '/') {
            while (i < got && raw[i] != '\n') {
                i++;
            }
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            continue;
        }
        b[o++] = c;
    }
    b[o] = '\0';
    free(raw);
    return b;
}

static int count_of(const char *hay, const char *needle)
{
    int n = 0;
    const char *p = hay;

    while ((p = strstr(p, needle)) != NULL) {
        n++;
        p++;
    }
    return n;
}

/* Where `needle` is in `hay`, or -1. */
static long at_of(const char *hay, const char *needle)
{
    const char *p = strstr(hay, needle);

    return p != NULL ? (long)(p - hay) : -1L;
}

static void test_sites(void)
{
    char *x = slurp_code("../wdm/rdcu_hcd_pdo.c");
    char *e = slurp_code("../ehci/usbdi.c");
    long a;
    long b;

    CHECK(x != NULL, "rdcu_hcd_pdo.c staged");
    CHECK(e != NULL, "usbdi.c staged");
    if (x != NULL) {
        /* the base rule kept, the CDC triple applied after it, once, at
           the compatible-id query alone, on the NT family alone */
        CHECK_EQ(count_of(x, "staticVOIDhcdClassTriple("), 1,
                 "rdcuxhci.sys: the base rule kept");
        CHECK_EQ(count_of(x, "RdcuUsbIdCdc("), 1,
                 "rdcuxhci.sys: the CDC rule called once");
        a = at_of(x, "caseBusQueryCompatibleIDs:hcdClassTriple(pdo,&cls,&sub,&prot);"
                     "if(RdcuUsbIdCdc(RdcuPlatIsNt()?1UL:0UL,pdo->DeviceDesc,"
                     "pdo->Config,pdo->ConfigLength,cdc)==RDCU_USBID_CDC){"
                     "cls=cdc[0];sub=cdc[1];prot=cdc[2];}");
        CHECK(a >= 0, "rdcuxhci.sys: base triple, then the CDC triple on NT");
        CHECK_EQ(count_of(x, "XhciFuncCompatCount(cls,sub,prot)==3"), 1,
                 "rdcuxhci.sys: the audio rule kept");
        free(x);
    }
    if (e != NULL) {
        CHECK_EQ(count_of(e, "staticvoidClassOf(UD_FUNC*F,UCHAR*C,UCHAR*S,UCHAR*Pr)"
                             "{constUCHAR*end=F->Cfg+F->CfgLen,*d=F->Cfg;"), 1,
                 "rdcuehci.sys: ClassOf as it was");
        CHECK_EQ(count_of(e, "if(F->Whole&&*C!=0&&*C!=0xEF){return;}"), 1,
                 "rdcuehci.sys: ClassOf's base rule kept");
        CHECK_EQ(count_of(e, "returnF->Whole&&CountIfaces(F)>1&&"
                             "(F->DevDesc[4]==0||(F->DevDesc[4]==0xEF&&F->DevDesc[5]==0x02&&"
                             "F->DevDesc[6]==0x01));"), 1,
                 "rdcuehci.sys: Composite as it was");
        CHECK_EQ(count_of(e, "Composite(F)"), 3,
                 "rdcuehci.sys: the device text's two uses of Composite as they were, and the query's");
        CHECK_EQ(count_of(e, "RdcuUsbIdCdc("), 1,
                 "rdcuehci.sys: the CDC rule called once");
        a = at_of(e, "caseBusQueryCompatibleIDs:if(RdcuUsbIdCompositeIds(RdcuPlatIsNt()?1UL:0UL,"
                     "Composite(F)?1UL:0UL,F->DevDesc[17])){");
        b = at_of(e, "}else{UCHARt[3];if(F->Whole&&RdcuUsbIdCdc(RdcuPlatIsNt()?1UL:0UL,"
                     "F->DevDesc,F->Cfg,F->CfgLen,t)==RDCU_USBID_CDC){c=t[0];s=t[1];"
                     "pr=t[2];}p=ClassIds(p,\"USB\\\\Class_\",c,s,pr);}");
        CHECK(a >= 0, "rdcuehci.sys: the composite branch first, one configuration on NT");
        CHECK_EQ(count_of(e, "RdcuUsbIdCompositeIds("), 1,
                 "rdcuehci.sys: the configuration test at the query alone");
        CHECK(b > a, "rdcuehci.sys: the CDC triple in the class branch, on NT");
        free(e);
    }
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_cdc();
    test_other_classes();
    test_malformed();
    test_composite_ids();
    test_sites();
    printf("test_usbid: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
