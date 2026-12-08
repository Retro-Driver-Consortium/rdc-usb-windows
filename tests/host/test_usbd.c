/*
 * test_usbd.c - host suite of this project's usbd.sys (src\wdm\usbd; design
 * record 0024, section 11).
 *
 * Descriptor bytes lie at the end of a page whose next page is not
 * accessible, so a read past the storage stops the suite. How much storage a
 * routine may count on is its signature's: the length passed, BufferEnd, or
 * the configuration's wTotalLength.
 *
 * The pool is this file's: blocks end at a canary, are filled with 0xA5 and
 * counted, and an allocation can be made to fail.
 *
 * Linked with rdc-usb-core's xhci_pipe.c (RDCU_USBD_WITH_CORE), the URB is
 * also walked as src\wdm\rdcu_hcd_cfg.c walks it.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef RDCU_USBD_WITH_CORE
#include "../include/xhci_pipe.h"
#endif
#include "../usbd/rdcu_usbd.h"
#include "test_harness.h"

/* ---- guarded storage ------------------------------------------------- */

#define PAGE 4096
#define STORE (PAGE * 4)

#if defined(_MSC_VER) || defined(__WATCOMC__)
void *__stdcall VirtualAlloc(void *, size_t, unsigned long, unsigned long);
int __stdcall VirtualProtect(void *, size_t, unsigned long, unsigned long *);
static RU_U8 *guard_make(void)
{
    unsigned long old;
    RU_U8 *p = (RU_U8 *)VirtualAlloc(NULL, STORE + PAGE, 0x3000UL, 0x04UL);
    if (p == NULL || !VirtualProtect(p + STORE, PAGE, 0x01UL, &old)) {
        printf("FAIL: no guarded storage\n");
        exit(2);
    }
    return p + STORE;
}
#else
#include <sys/mman.h>
static RU_U8 *guard_make(void)
{
    RU_U8 *p = (RU_U8 *)mmap(NULL, STORE + PAGE, PROT_READ | PROT_WRITE,
                             MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == (RU_U8 *)MAP_FAILED || mprotect(p + STORE, PAGE, PROT_NONE) != 0) {
        printf("FAIL: no guarded storage\n");
        exit(2);
    }
    return p + STORE;
}
#endif

static RU_U8 *edge;             /* the first byte that may not be touched */

/* n bytes of `from`, ending at the guard */
static RU_U8 *put(const void *from, RU_U32 n)
{
    memset(edge - STORE, 0xEE, STORE);
    memcpy(edge - n, from, n);
    return edge - n;
}

/* ---- the pool -------------------------------------------------------- */

#define CANARY 32
#define HEAD   16
static int pool_live, pool_calls, pool_fail;    /* fail: the nth call, from 1 */
static RU_U32 pool_last;

void *RdcuUsbdAlloc(RU_U32 bytes)
{
    RU_U8 *p;
    pool_calls++;
    if (pool_fail != 0 && pool_calls == pool_fail) {
        return NULL;
    }
    p = (RU_U8 *)malloc(HEAD + bytes + CANARY);
    if (p == NULL) {
        exit(3);
    }
    memset(p, 0xA5, HEAD + bytes + CANARY);
    memcpy(p, &bytes, sizeof(bytes));
    memset(p + HEAD + bytes, 0x5A, CANARY);
    pool_live++;
    pool_last = bytes;
    return p + HEAD;
}

static int block_whole(const void *q)
{
    const RU_U8 *p = (const RU_U8 *)q - HEAD;
    RU_U32 bytes;
    int i;
    memcpy(&bytes, p, sizeof(bytes));
    for (i = 0; i < CANARY; i++) {
        if (p[HEAD + bytes + i] != 0x5A) {
            return 0;
        }
    }
    return 1;
}

void RdcuUsbdFree(void *q)
{
    CHECK(block_whole(q), "nothing written past a pool block");
    pool_live--;
    free((RU_U8 *)q - HEAD);
}

static void pool_reset(int fail)
{
    pool_calls = 0;
    pool_fail = fail;
}

/* ---- fixtures -------------------------------------------------------- */

/* a HID keyboard: one interface, its HID descriptor, one endpoint */
static const RU_U8 kbd[34] = {
    9, 2, 34, 0, 1, 1, 0, 0xA0, 50,
    9, 4, 0, 0, 1, 3, 1, 1, 0,
    9, 0x21, 0x10, 1, 0, 1, 0x22, 63, 0,
    7, 5, 0x81, 3, 8, 0, 10 };

/* a composite: 0/0 (1 endpoint), 1/0 (none), 1/1 (2), an interface
 * association, 2/0 (3) with a class descriptor; 1/0's descriptor is 10 bytes */
static const RU_U8 comp[] = {
    9, 2, 112, 0, 3, 1, 0, 0x80, 50,                    /*   0 */
    9, 4, 0, 0, 1, 3, 1, 2, 0,                          /*   9 */
    7, 5, 0x81, 3, 8, 0, 10,                            /*  18 */
    10, 4, 1, 0, 0, 8, 6, 80, 0, 0xEE,                  /*  25 */
    9, 4, 1, 1, 2, 8, 6, 98, 0,                         /*  35 */
    7, 5, 0x82, 2, 64, 0, 0,                            /*  44 */
    7, 5, 0x03, 2, 64, 0, 0,                            /*  51 */
    8, 0x0B, 2, 1, 2, 2, 1, 0,                          /*  58 */
    9, 4, 2, 0, 3, 2, 2, 1, 0,                          /*  66 */
    4, 0x24, 0, 1,                                      /*  75 */
    7, 5, 0x84, 3, 8, 0, 10,                            /*  79 */
    7, 5, 0x85, 2, 64, 0, 0,                            /*  86 */
    7, 5, 0x06, 2, 64, 0, 0,                            /*  93 */
    12, 0x30, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };          /* 100, to 112 */

#define ANY (-1)

/* The sizes written out, not the header's: USBD_PIPE_INFORMATION 20 bytes (24
 * with 64-bit pointers), USBD_INTERFACE_INFORMATION 16 (24) before its pipes,
 * _URB_SELECT_CONFIGURATION 24 (40) before its interface. */
#define W64    (sizeof(void *) == 8)
#define IFB(n) ((W64 ? 24U : 16U) + (RU_U32)(n) * (W64 ? 24U : 20U))
#define SELB   (W64 ? 40U : 24U)

/* ---- ParseDescriptors ------------------------------------------------ */

static void t_parse(void)
{
    RU_U8 *b = put(kbd, sizeof(kbd));
    RU_U8 bad[16];
    RU_U32 i;
    RU_U32 most;

    CHECK(USBD_ParseDescriptors(b, 34, b, 2) == b, "the first");
    CHECK(USBD_ParseDescriptors(b, 34, b, 4) == b + 9, "a middle one");
    CHECK(USBD_ParseDescriptors(b, 34, b, 0x21) == b + 18, "a class one");
    CHECK(USBD_ParseDescriptors(b, 34, b, 5) == b + 27, "the last, ending at the end");
    CHECK(USBD_ParseDescriptors(b, 34, b, 3) == NULL, "absent");
    CHECK(USBD_ParseDescriptors(b, 34, b, 0x104) == NULL, "a type past a byte");
    CHECK(USBD_ParseDescriptors(b, 34, b, -1) == NULL, "-1 is no type");
    CHECK(USBD_ParseDescriptors(b, 34, b + 18, 4) == NULL, "none after the start");
    CHECK(USBD_ParseDescriptors(b, 34, b + 9, 4) == b + 9, "at the start");
    CHECK(USBD_ParseDescriptors(b, 34, b + 34, 5) == NULL, "the start at the end");
    CHECK(USBD_ParseDescriptors(b, 34, b + 35, 5) == NULL, "the start past the end");
    CHECK(USBD_ParseDescriptors(b, 34, b - 1, 0xEE) == NULL, "the start before the buffer");
    CHECK(USBD_ParseDescriptors(b, 34, NULL, 5) == NULL, "no start");
    CHECK(USBD_ParseDescriptors(NULL, 34, b, 5) == NULL, "no buffer");
    CHECK(USBD_ParseDescriptors(b, 0, b, 2) == NULL, "no bytes");
    CHECK(USBD_ParseDescriptors(b, 1, b, 2) == NULL, "one byte");
    CHECK(USBD_ParseDescriptors(b, 33, b, 5) == NULL, "the last one cut short");
    CHECK(USBD_ParseDescriptors(b, 33, b, 0x21) == b + 18, "the one before it");
#ifdef _WIN64
    most = 0xFFFFFFFFU;                         /* no 32-bit length wraps */
#else
    most = sizeof(void *) == 8 ? 0xFFFFFFFFU : 0xFFFFFFFFU - (RU_U32)(RU_UPTR)b;
#endif
    CHECK(USBD_ParseDescriptors(b, most, b, 4) == b + 9, "the largest length, to a match");
    if (most != 0xFFFFFFFFU) {
        CHECK(USBD_ParseDescriptors(b, most + 1, b, 4) == NULL, "a length that wraps by one");
        CHECK(USBD_ParseDescriptors(b, 0xFFFFFFFFU, b, 4) == NULL, "a length that wraps");
    }

    b = put(comp, 112);                         /* an endpoint 17 bytes before it */
    CHECK(USBD_ParseDescriptors(b + 35, 0xFFFFFFFFU, b + 18, 5) == NULL,
          "the start before the buffer, the largest length");

    memset(bad, 0, sizeof(bad));
    bad[0] = 2; bad[1] = 7; bad[2] = 0; bad[3] = 9;
    b = put(bad, 4);
    CHECK(USBD_ParseDescriptors(b, 4, b, 7) == b, "a length of 2");
    CHECK(USBD_ParseDescriptors(b, 4, b, 9) == NULL, "a length of 0 ends the walk");
    /* a step of 1 from offset 2 would see a whole descriptor of type 4 at 3 */
    bad[2] = 1; bad[3] = 2; bad[4] = 4;
    b = put(bad, 5);
    CHECK(USBD_ParseDescriptors(b, 5, b, 2) == NULL, "a length of 1 is not returned");
    CHECK(USBD_ParseDescriptors(b, 5, b, 4) == NULL, "a length of 1 ends the walk");
    bad[2] = 255; bad[3] = 9;
    b = put(bad, 4);
    CHECK(USBD_ParseDescriptors(b, 4, b, 9) == NULL, "past the end is not returned");
    for (i = 0; i < 4; i++) {
        bad[0] = 2; bad[1] = 1; bad[2] = 8;
        b = put(bad, 2 + i);
        CHECK(USBD_ParseDescriptors(b, 2 + i, b, 0x55) == NULL, "odd bytes at the end");
    }
}

/* ---- ParseConfigurationDescriptorEx and the older form --------------- */

static RU_U8 *ex(RU_U8 *b, RU_U8 *s, RU_S32 n, RU_S32 a, RU_S32 k, RU_S32 u, RU_S32 p)
{
    return (RU_U8 *)USBD_ParseConfigurationDescriptorEx(b, s, n, a, k, u, p);
}

static void t_ex(void)
{
    RU_U8 c[300];
    RU_U8 *b = put(comp, sizeof(comp));

    CHECK_EQ(sizeof(comp), 112, "the fixture's size");
    CHECK(ex(b, b, ANY, ANY, ANY, ANY, ANY) == b + 9, "any");
    CHECK(ex(b, b + 9, ANY, ANY, ANY, ANY, ANY) == b + 9, "the one at the start counts");
    CHECK(ex(b, b + 18, ANY, ANY, ANY, ANY, ANY) == b + 25, "the next");
    CHECK(ex(b, b, 1, ANY, ANY, ANY, ANY) == b + 25, "by number");
    CHECK(ex(b, b, ANY, 1, ANY, ANY, ANY) == b + 35, "by alternate");
    CHECK(ex(b, b, ANY, ANY, 2, ANY, ANY) == b + 66, "by class");
    CHECK(ex(b, b, ANY, ANY, ANY, 6, ANY) == b + 25, "by subclass");
    CHECK(ex(b, b, ANY, ANY, ANY, ANY, 98) == b + 35, "by protocol");
    CHECK(ex(b, b, 1, 1, 8, 6, 98) == b + 35, "by all");
    CHECK(ex(b, b, 2, 1, 8, 6, 98) == NULL, "all but the number");
    CHECK(ex(b, b, 1, 2, 8, 6, 98) == NULL, "all but the alternate");
    CHECK(ex(b, b, 1, 1, 9, 6, 98) == NULL, "all but the class");
    CHECK(ex(b, b, 1, 1, 8, 7, 98) == NULL, "all but the subclass");
    CHECK(ex(b, b, 1, 1, 8, 6, 99) == NULL, "all but the protocol");
    CHECK(ex(b, b, 0x101, ANY, ANY, ANY, ANY) == NULL, "a number past a byte");
    CHECK(ex(b, b, ANY, -2, ANY, ANY, ANY) == NULL, "only -1 is any");
    CHECK(ex(b, b - 1, ANY, ANY, ANY, ANY, ANY) == NULL, "a start before the buffer");
    CHECK(ex(b, NULL, ANY, ANY, ANY, ANY, ANY) == NULL, "no start");
    CHECK(ex(b, b + 112, ANY, ANY, ANY, ANY, ANY) == NULL, "a start at the end");
    CHECK(ex(NULL, b, ANY, ANY, ANY, ANY, ANY) == NULL, "no configuration");

    CHECK(USBD_ParseConfigurationDescriptor(b, 1, 1) == b + 35, "older, both");
    CHECK(USBD_ParseConfigurationDescriptor(b, 2, 0) == b + 66, "older, last");
    CHECK(USBD_ParseConfigurationDescriptor(b, 0xFF, 1) == b + 35, "older, any number");
    CHECK(USBD_ParseConfigurationDescriptor(b, 2, 0xFF) == b + 66, "older, any alternate");
    CHECK(USBD_ParseConfigurationDescriptor(b, 0xFE, 0) == NULL, "older, 0xFE is a number");
    CHECK(USBD_ParseConfigurationDescriptor(b, 3, 0) == NULL, "older, absent");
    CHECK(USBD_ParseConfigurationDescriptor(NULL, 0, 0) == NULL, "older, none");

    memcpy(c, comp, 112);
    c[2] = 8;
    b = put(c, 112);
    CHECK(ex(b, b, ANY, ANY, ANY, ANY, ANY) == NULL, "wTotalLength 8");
    c[2] = 0;
    b = put(c, 112);
    CHECK(ex(b, b, ANY, ANY, ANY, ANY, ANY) == NULL, "wTotalLength 0");
    c[2] = 65;
    b = put(c, 112);
    CHECK(ex(b, b, 2, ANY, ANY, ANY, ANY) == NULL, "wTotalLength before it");

    /* both bytes of wTotalLength: 112 and a 150 of padding, then one more */
    memset(c, 0, sizeof(c));
    memcpy(c, comp, 112);
    c[112] = 150; c[113] = 0x40;
    memcpy(c + 262, kbd + 9, 9);
    c[264] = 7;
    c[2] = (RU_U8)(271 & 255); c[3] = 1;
    b = put(c, 271);
    CHECK(ex(b, b, 7, ANY, ANY, ANY, ANY) == b + 262, "both bytes of wTotalLength");

    memcpy(c, comp, 112);
    c[18] = 7; c[19] = 4;
    b = put(c, 112);
    CHECK(ex(b, b + 18, ANY, ANY, ANY, ANY, ANY) == b + 25, "one too short is passed over");
}

/* ---- GetInterfaceLength ---------------------------------------------- */

static void t_len(void)
{
    RU_U8 c[112];
    RU_U8 *b = put(comp, sizeof(comp));

    CHECK_EQ(USBD_GetInterfaceLength(b + 9, b + 112), 16, "to the next interface");
    CHECK_EQ(USBD_GetInterfaceLength(b + 25, b + 112), 10, "no endpoints, ten bytes");
    CHECK_EQ(USBD_GetInterfaceLength(b + 35, b + 112), 31, "with the association before the next");
    CHECK_EQ(USBD_GetInterfaceLength(b + 66, b + 112), 46, "class descriptors, to the end");
    CHECK_EQ(USBD_GetInterfaceLength(b + 66, b + 86), 20, "to BufferEnd");
    CHECK_EQ(USBD_GetInterfaceLength(b + 66, b + 90), 20, "BufferEnd inside one");
    CHECK_EQ(USBD_GetInterfaceLength(b + 66, b + 70), 0, "BufferEnd inside the interface");
    CHECK_EQ(USBD_GetInterfaceLength(b + 66, b + 66), 0, "BufferEnd at the interface");
    CHECK_EQ(USBD_GetInterfaceLength(b + 66, b + 60), 0, "BufferEnd before it");
    CHECK_EQ(USBD_GetInterfaceLength(NULL, b), 0, "none");
    memcpy(c, comp, 112);
    c[79] = 0;
    b = put(c, 112);
    CHECK_EQ(USBD_GetInterfaceLength(b + 66, b + 112), 13, "ends at a length of 0");
    c[79] = 1;
    b = put(c, 112);
    CHECK_EQ(USBD_GetInterfaceLength(b + 66, b + 112), 13, "ends at a length of 1");
    c[79] = 200;
    b = put(c, 112);
    CHECK_EQ(USBD_GetInterfaceLength(b + 66, b + 112), 13, "ends at one past the end");
}

/* ---- CreateConfigurationRequestEx ------------------------------------ */

/* A URB made from the list, every byte held; 1 when it was made. */
static int held(void *cfg, RU_LIST *list, RU_U32 n)
{
    RU_SELECT *u;
    RU_SELECT *ws;
    RU_IFACE *w;
    RU_U8 *want;
    RU_U8 *p;
    RU_U8 *end;
    RU_U32 bytes = SELB;
    RU_U32 base = IFB(0);
    RU_U32 at;
    RU_U32 i;
    RU_U32 k;
    RU_U32 got;
    const RU_U8 *d;
    int live = pool_live;
    int refused = 0;

    for (i = 0; i < n; i++) {
        bytes += IFB(((const RU_U8 *)list[i].InterfaceDescriptor)[4]);
    }
    pool_reset(0);
    u = USBD_CreateConfigurationRequestEx(cfg, list);
    CHECK(u != NULL, "made");
    if (u == NULL) {
        return 0;
    }
    CHECK_EQ(pool_live, live + 1, "one block");
    CHECK_EQ(u->Length, bytes, "Length exact");
    CHECK(block_whole(u), "written inside the block");
    if (pool_last < bytes) {
        CHECK(0, "the block holds the URB");
        return 0;
    }
    want = (RU_U8 *)malloc(pool_last + sizeof(RU_IFACE));
    if (want == NULL) {
        exit(3);
    }
    memset(want, 0, pool_last + sizeof(RU_IFACE));
    ws = (RU_SELECT *)want;
    ws->Length = (RU_U16)bytes;
    ws->Function = 0;
    ws->ConfigurationDescriptor = cfg;
    at = SELB;
    for (i = 0; i < n; i++) {
        d = (const RU_U8 *)list[i].InterfaceDescriptor;
        CHECK(at + sizeof(RU_IFACE) <= pool_last, "the declared Pipes[0] in the block");
        CHECK((RU_U8 *)list[i].Interface == (RU_U8 *)u + at, "Interface set, contiguous");
        w = (RU_IFACE *)(want + at);
        w->Length = (RU_U16)IFB(d[4]);
        w->InterfaceNumber = d[2];
        w->AlternateSetting = d[3];
        w->NumberOfPipes = d[4];
        for (k = 0; k < d[4]; k++) {
            w->Pipes[k].MaximumTransferSize = 4096;
        }
        at += IFB(d[4]);
    }
    CHECK_EQ(at, bytes, "the interfaces end at Length");
    CHECK(memcmp(want, u, pool_last) == 0, "every byte, the reserve's too");
    free(want);

    /* as src\wdm\ehci\usbdi.c walks it: to Length, ending at a Length of 0 */
    p = (RU_U8 *)&u->Interface;
    end = (RU_U8 *)u + u->Length;
    got = 0;
    while ((RU_U32)(end - p) >= base && ((RU_IFACE *)p)->Length != 0) {
        if (((RU_IFACE *)p)->Length > (RU_U32)(end - p)) {
            CHECK(0, "EHCI: an interface past Length");
            break;
        }
        p += ((RU_IFACE *)p)->Length;
        got++;
    }
    CHECK_EQ(got, n, "EHCI: the interfaces asked for");
    CHECK(p == end, "EHCI: nothing after");
#ifdef RDCU_USBD_WITH_CORE
    /* as src\wdm\rdcu_hcd_cfg.c does: while the fixed bytes are left, a
     * Length below them refuses the request */
    p = (RU_U8 *)&u->Interface;
    end = p + XhciPipeSelectListBytes(u->Length, SELB,
                                      u->Interface.Length, base);
    got = 0;
    while (!refused && p + base <= end) {
        w = (RU_IFACE *)p;
        if (w->Length < base || p + w->Length > end) {
            refused = 1;
        } else {
            got++;
            p += w->Length;
        }
    }
    CHECK_EQ(got, n, "xHCI: the interfaces asked for");
#endif
    CHECK(!refused, "xHCI: not refused");
    RdcuUsbdFree(u);
    CHECK_EQ(pool_live, live, "freed");
    return 1;
}

static RU_U8 ifd[40][9];

/* list entry i, an interface descriptor of its own with `eps` endpoints */
static void ent(RU_LIST *l, int i, RU_U8 num, RU_U8 alt, RU_U8 eps)
{
    RU_U8 *d = ifd[i];
    d[0] = 9; d[1] = 4; d[2] = num; d[3] = alt; d[4] = eps;
    d[5] = 0x11; d[6] = 0x22; d[7] = 0x33; d[8] = 0;
    l[i].InterfaceDescriptor = d;
    l[i].Interface = NULL;
    l[i + 1].InterfaceDescriptor = NULL;
    l[i + 1].Interface = NULL;
}

static void t_createex(void)
{
    static RU_LIST l[42];
    RU_U8 cfg[9];
    RU_U32 i;
    RU_U32 n;
    RU_U32 total;
    int made;
    int past;

    memcpy(cfg, kbd, 9);
    l[0].InterfaceDescriptor = NULL;
    held(cfg, l, 0);
    for (i = 0; i <= 30; i++) {
        ent(l, 0, 3, 1, (RU_U8)i);
        held(cfg, l, 1);
    }
    ent(l, 0, 0, 0, 255);
    held(cfg, l, 1);
    for (i = 0; i < 32; i++) {                  /* no endpoints anywhere */
        ent(l, (int)i, (RU_U8)i, 0, 0);
        held(cfg, l, i + 1);
    }
    for (i = 0; i < 32; i++) {
        ent(l, (int)i, (RU_U8)i, 0, (RU_U8)(i % 5));
    }
    held(cfg, l, 32);
    ent(l, 0, 5, 0, 1); ent(l, 1, 2, 0, 0);     /* out of order */
    held(cfg, l, 2);
    ent(l, 0, 1, 0, 1); ent(l, 1, 1, 1, 2);     /* two alternates of one */
    held(cfg, l, 2);
    ent(l, 0, 1, 0, 1); ent(l, 1, 1, 0, 1);     /* repeated; more than bNumInterfaces */
    held(cfg, l, 2);

    /* both sides of a USHORT: the sizes step by an interface or a pipe */
    made = past = 0;
    n = (0xFFFF - SELB) / IFB(255);
    for (i = 0; i < n; i++) {
        ent(l, (int)i, (RU_U8)i, 0, 255);
    }
    total = SELB + n * IFB(255);
    ent(l, (int)n, (RU_U8)n, 0, 0);
    for (i = 0; i <= 255; i++) {
        ifd[n][4] = (RU_U8)i;
        pool_reset(0);
        if (total + IFB(i) <= 0xFFFF) {
            made += held(cfg, l, n + 1);
        } else {
            past++;
            CHECK(USBD_CreateConfigurationRequestEx(cfg, l) == NULL, "past a USHORT");
            CHECK_EQ(pool_calls, 0, "and nothing allocated");
        }
    }
    CHECK(made > 0 && past > 0, "both sides of the limit were met");

    ent(l, 0, 0, 0, 2);
    pool_reset(1);
    CHECK(USBD_CreateConfigurationRequestEx(cfg, l) == NULL, "no memory");
    CHECK_EQ(pool_live, 0, "nothing left");
    pool_reset(0);
    CHECK(USBD_CreateConfigurationRequestEx(NULL, l) == NULL, "no configuration");
    CHECK(USBD_CreateConfigurationRequestEx(cfg, NULL) == NULL, "no list");
    CHECK_EQ(pool_calls, 0, "nothing allocated for either");
}

/* ---- CreateConfigurationRequest -------------------------------------- */

static void t_create(void)
{
    RU_U8 c[400];
    RU_U8 *b = put(comp, sizeof(comp));
    RU_SELECT *u;
    RU_IFACE *f;
    RU_U16 siz = 0x7777;
    RU_U32 i;
    RU_U32 n;

    pool_reset(0);
    u = USBD_CreateConfigurationRequest(b, &siz);
    CHECK(u != NULL, "made");
    CHECK_EQ(pool_live, 1, "the work list freed");
    if (u != NULL) {
        CHECK_EQ(siz, SELB + IFB(1) + IFB(0) +
                 IFB(3), "the size");
        CHECK_EQ(u->Length, siz, "and in the URB");
        CHECK(u->ConfigurationDescriptor == b, "the configuration");
        f = &u->Interface;
        CHECK_EQ(f->InterfaceNumber * 256 + f->AlternateSetting, 0, "0/0");
        f = (RU_IFACE *)((RU_U8 *)f + f->Length);
        CHECK_EQ(f->InterfaceNumber * 256 + f->AlternateSetting, 256, "1/0, not 1/1");
        f = (RU_IFACE *)((RU_U8 *)f + f->Length);
        CHECK_EQ(f->InterfaceNumber * 256 + f->AlternateSetting, 512, "2/0");
        RdcuUsbdFree(u);
    }
    for (i = 1; i <= 2; i++) {
        siz = 0x7777;
        pool_reset((int)i);
        CHECK(USBD_CreateConfigurationRequest(b, &siz) == NULL, "an allocation failing");
        CHECK_EQ(pool_calls, i, "that one");
        CHECK_EQ(pool_live, 0, "nothing left");
        CHECK_EQ(siz, 0, "the size 0");
    }
    pool_reset(0);
    siz = 0x7777;
    CHECK(USBD_CreateConfigurationRequest(NULL, &siz) == NULL, "none");
    CHECK_EQ(siz, 0, "its size 0");
    u = USBD_CreateConfigurationRequest(b, NULL);
    CHECK(u != NULL, "no place for the size");
    if (u != NULL) {
        RdcuUsbdFree(u);
    }

    /* fewer interfaces than bNumInterfaces, and one number twice */
    memcpy(c, kbd, 34);
    c[4] = 5;
    memcpy(c + 34, kbd + 9, 9);
    c[2] = 43;
    b = put(c, 43);
    u = USBD_CreateConfigurationRequest(b, &siz);
    CHECK(u != NULL, "fewer, and one twice");
    CHECK_EQ(siz, SELB + IFB(1), "each number once");
    if (u != NULL) {
        RdcuUsbdFree(u);
    }
    c[2] = 9;
    b = put(c, 9);
    u = USBD_CreateConfigurationRequest(b, &siz);
    CHECK(u != NULL, "no interface");
    CHECK_EQ(siz, SELB, "a URB with none");
    if (u != NULL) {
        RdcuUsbdFree(u);
    }

    /* alternate 1 before alternate 0 */
    memcpy(c, kbd, 9);
    memcpy(c + 9, kbd + 9, 9);
    memcpy(c + 18, kbd + 9, 9);
    c[12] = 1; c[13] = 4;
    c[2] = 27;
    b = put(c, 27);
    u = USBD_CreateConfigurationRequest(b, &siz);
    CHECK(u != NULL, "alternate 1 first");
    CHECK_EQ(siz, SELB + IFB(1), "alternate 0 the one taken");
    if (u != NULL) {
        CHECK_EQ(u->Interface.AlternateSetting, 0, "and named");
        RdcuUsbdFree(u);
    }

    /* forty, past WINUSB's 32, the numbers in two runs, 255 the last */
    memcpy(c, kbd, 9);
    n = 9 + 40 * 9;
    c[2] = (RU_U8)n;
    c[3] = (RU_U8)(n >> 8);
    for (i = 0; i < 40; i++) {
        memcpy(c + 9 + i * 9, kbd + 9, 9);
        c[9 + i * 9 + 2] = (RU_U8)(i < 20 ? i : 216 + i);
    }
    b = put(c, n);
    u = USBD_CreateConfigurationRequest(b, &siz);
    CHECK(u != NULL, "forty");
    CHECK_EQ(siz, SELB + 40 * IFB(1), "all forty");
    if (u != NULL) {
        RdcuUsbdFree(u);
    }
    CHECK_EQ(pool_live, 0, "nothing left");
}

/* ---- the rest -------------------------------------------------------- */

static void t_rest(void)
{
    RU_VERSION v;

    v.USBDI_Version = v.Supported_USB_Version = 0xEEEEEEEEU;
    USBD_GetUSBDIVersion(&v);
    CHECK_EQ(v.USBDI_Version, 0x200, "USBDI");
    CHECK_EQ(v.Supported_USB_Version, 0x100, "USB");
    USBD_GetUSBDIVersion(NULL);
    USBD_Debug_LogEntry("x", 1, 2, 3);
    CHECK_EQ(USBD_CalculateUsbBandwidth(64, 0, 0), 0, "control");
    CHECK_EQ(USBD_CalculateUsbBandwidth(64, 2, 0), 0, "bulk");
    CHECK_EQ(USBD_CalculateUsbBandwidth(8, 0, 1), 0, "control, low speed");
    CHECK_EQ(USBD_CalculateUsbBandwidth(0, 1, 0), 84, "isochronous 0");
    CHECK_EQ(USBD_CalculateUsbBandwidth(1023, 1, 0), 9632, "isochronous 1023");
    CHECK_EQ(USBD_CalculateUsbBandwidth(0, 3, 0), 121, "interrupt 0");
    CHECK_EQ(USBD_CalculateUsbBandwidth(8, 3, 0), 196, "interrupt 8");
    CHECK_EQ(USBD_CalculateUsbBandwidth(64, 3, 0), 718, "interrupt 64");
    CHECK_EQ(USBD_CalculateUsbBandwidth(8, 3, 1), 1568, "interrupt 8, low speed");
    CHECK_EQ(USBD_CalculateUsbBandwidth(8, 4, 0), 0, "no such type");
}

/* ---- random bytes ---------------------------------------------------- */

static RU_U32 seed = 0x0024A5C3U;

static RU_U32 rnd(RU_U32 n)
{
    seed = (seed * 1103515245U + 12345U) & 0x7FFFFFFFU;
    return n != 0 ? (seed >> 8) % n : 0;
}

static void fill(RU_U8 *c, RU_U32 n)
{
    RU_U32 i;
    RU_U32 small = rnd(2);

    for (i = 0; i < n; i++) {
        c[i] = (RU_U8)(small ? rnd(12) : rnd(256));
    }
}

static void t_random(void)
{
    RU_U8 c[520];
    RU_U8 *b;
    RU_U8 *d;
    RU_U32 run;
    RU_U32 n;
    RU_U32 w;
    RU_SELECT *u;
    RU_U16 siz;
    RU_LIST l[3];
    int ok = 1;

    for (run = 0; run < 10000; run++) {
        /* ParseDescriptors: the length exact, the start in and around it */
        n = rnd(513);
        fill(c, n);
        b = put(c, n);
        d = (RU_U8 *)USBD_ParseDescriptors(b, n, b + rnd(n + 3) - 1, (RU_S32)rnd(13));
        if (d != NULL && (d < b || d + 2 > b + n || d + d[0] > b + n)) {
            ok = 0;
        }

        /* GetInterfaceLength: 9 bytes or more, BufferEnd in them */
        n = 9 + rnd(504);
        fill(c, n);
        b = put(c, n);
        w = rnd(2) ? n : rnd(n + 1);
        if (USBD_GetInterfaceLength(b, b + w) > w) {
            ok = 0;
        }

        /* a configuration's: the storage is wTotalLength, or more */
        n = 9 + rnd(504);
        fill(c, n);
        w = rnd(4) ? n : rnd(n + 1);
        if (rnd(4)) {
            c[0] = 9;
            c[1] = 2;
        }
        c[2] = (RU_U8)w;
        c[3] = (RU_U8)(w >> 8);
        b = put(c, n);
        d = ex(b, b + (rnd(2) ? 0 : rnd(n)), (RU_S32)rnd(4) - 1, (RU_S32)rnd(3) - 1,
               (RU_S32)rnd(3) - 1, -1, -1);
        if (d != NULL && (d < b || d + 9 > b + w || d + d[0] > b + w)) {
            ok = 0;
        }
        d = (RU_U8 *)USBD_ParseConfigurationDescriptor(b, (RU_U8)rnd(256), (RU_U8)rnd(3));
        if (d != NULL && (d < b || d + 9 > b + w)) {
            ok = 0;
        }
        pool_reset((int)rnd(4));
        u = USBD_CreateConfigurationRequest(b, &siz);
        if ((u == NULL) != (siz == 0) || (u != NULL && u->Length != siz)) {
            ok = 0;
        }
        if (u != NULL) {
            RdcuUsbdFree(u);
        }
        if (pool_live != 0) {
            ok = 0;
        }

        /* CreateEx: whole interface descriptors of any bytes */
        fill(c, 18);
        b = put(c, 18);
        l[0].InterfaceDescriptor = b;
        l[1].InterfaceDescriptor = b + 9;
        l[2].InterfaceDescriptor = NULL;
        pool_reset(0);
        u = USBD_CreateConfigurationRequestEx(b, l);
        if (u == NULL || u->Length != SELB + IFB(b[4]) +
                                          IFB(b[13])) {
            ok = 0;
        }
        if (u != NULL) {
            RdcuUsbdFree(u);
        }
    }
    CHECK(ok, "ten thousand runs, seed 0x0024A5C3");
}

/* ---- Windows 7's four (record 0024, section 3.4) --------------------- */

#include "usbd_w7_vectors.h"

#define KEY ((void *)0x4B4559)
#define PDO ((void *)0x9D0)
static const USBDV_REG *reg_now;
static int q_calls, opens, closes, bad_args;
static RU_U32 q_len;

void *RdcuUsbdAllocPaged(RU_U32 bytes)
{
    return RdcuUsbdAlloc(bytes);
}

RU_U32 RdcuUsbdQueryFull(void *Handle, RU_U16 *Name, void *Buffer,
                         RU_U32 Length, RU_U32 *ResultLength)
{
    static const char want[] = "RdcuProbe";
    unsigned long got = 0;
    RU_U32 status;
    int i;
    for (i = 0; i < (int)sizeof(want); i++) {
        if (Name == NULL || Name[i] != (RU_U16)(unsigned char)want[i]) {
            bad_args++;
            break;
        }
    }
    if (Handle != KEY) {
        bad_args++;
    }
    q_calls++;
    q_len = Length;
    status = (RU_U32)usbdv_query(reg_now, (unsigned char *)Buffer, Length, &got);
    *ResultLength = (RU_U32)got;
    return status;
}

RU_U32 RdcuUsbdOpenDriverKey(void *Pdo, void **Handle)
{
    opens++;
    if (Pdo != PDO) {
        bad_args++;
    }
    if (reg_now->Pdo == 2) {
        return 0xC0000034UL;
    }
    *Handle = KEY;
    return RU_STATUS_SUCCESS;
}

void RdcuUsbdCloseKey(void *Handle)
{
    closes++;
    if (Handle != KEY) {
        bad_args++;
    }
}

/* Every Validate case of the shared file, the descriptor's last byte at the
 * guard, so that a read past the buffer stops the suite. */
static void t_w7_validate(void)
{
    int i, bad = 0;
    for (i = 0; i < USBDV_VALIDATE_COUNT; i++) {
        const USBDV_VALIDATE *v = &usbdv_validate[i];
        RU_U8 *b = put(usbdv_bytes + v->First, v->Count);
        RU_U8 *sentinel = (RU_U8 *)&bad;
        RU_U8 *off = sentinel;
        RU_U32 st;
        long at;
        pool_reset(v->FailAlloc);
        st = USBD_ValidateConfigurationDescriptor((v->Flags & 1) ? NULL : b,
                                                  v->BufferLength, v->Level,
                                                  (v->Flags & 2) ? NULL : &off,
                                                  0x31337);
        at = off == sentinel ? -2 : off == NULL ? -1 : (long)(off - b);
        if (st != (RU_U32)v->Status || at != v->Offset || pool_live != 0) {
            printf("  Validate case %d: 0x%08lX at %ld, Windows 7 0x%08lX at %ld\n", i,
                   (unsigned long)st, at, (unsigned long)v->Status, v->Offset);
            bad++;
        }
    }
    CHECK_EQ(bad, 0, "Validate answers as Windows 7's usbd.sys on every shared case");
}

static void t_w7_registry(void)
{
    static RU_U16 name[] = { 'R', 'd', 'c', 'u', 'P', 'r', 'o', 'b', 'e', 0 };
    int i, bad = 0;
    for (i = 0; i < USBDV_REG_COUNT; i++) {
        const USBDV_REG *r = &usbdv_reg[i];
        RU_U8 data[24];
        RU_U32 st;
        reg_now = r;
        q_calls = opens = closes = bad_args = 0;
        q_len = 0;
        memset(data, 0xCC, sizeof(data));
        pool_reset(r->FailAlloc);
        if (r->Pdo != 0) {
            st = USBD_GetPdoRegistryParameter(PDO, data, (RU_U32)r->DataLength, name,
                                              (RU_U32)r->KeyNameLength);
        } else {
            st = USBD_GetRegistryKeyValue(KEY, name, (RU_U32)r->KeyNameLength, data,
                                          (RU_U32)r->DataLength);
        }
        if (st != (RU_U32)r->Status || q_len != r->QueryLength ||
            q_calls != (int)r->QueryCalls || memcmp(data, r->Data, sizeof(data)) != 0 ||
            bad_args != 0 || pool_live != 0 || opens != (r->Pdo != 0) ||
            closes != (r->Pdo == 1)) {
            printf("  registry case %d: 0x%08lX, Windows 7 0x%08lX\n", i,
                   (unsigned long)st, (unsigned long)r->Status);
            bad++;
        }
    }
    CHECK_EQ(bad, 0, "the registry routines answer as Windows 7's usbd.sys on every shared case");
}

static void t_w7_bustime(void)
{
    RU_U32 frame = 0x5A5A5A5AUL;
    CHECK_EQ(USBD_QueryBusTime(PDO, &frame), RU_STATUS_NOT_SUPPORTED,
             "QueryBusTime answers STATUS_NOT_SUPPORTED, as Windows 7's");
    CHECK_EQ(frame, 0x5A5A5A5AUL, "QueryBusTime leaves CurrentFrame as it was");
    CHECK_EQ(USBD_QueryBusTime(NULL, NULL), RU_STATUS_NOT_SUPPORTED,
             "QueryBusTime with NULL arguments too");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    edge = guard_make();
    t_parse();
    t_ex();
    t_len();
    t_createex();
    t_create();
    t_rest();
    t_random();
    t_w7_validate();
    t_w7_registry();
    t_w7_bustime();
    CHECK_EQ(pool_live, 0, "no pool block left");
    printf("test_usbd: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
