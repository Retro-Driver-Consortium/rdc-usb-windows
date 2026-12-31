/*
 * test_trlgx.c - the USB Tree's reading of the log export,
 * IOCTL_RDCU_LOGX (src/tree/rdcu_tr_lgx.c; design record 0064, section
 * 9.2), and the one logging scale's table (src/include/rdculvl.h, section
 * 9.3). Images are built here word by word in the export's layout
 * (src/include/rdculogx.h, which test_lgx holds to rdc-usb-core's
 * rdcuhost.h): an EHCI controller's answer of rdcuehci.sys, with its
 * identity, the export's counts and the text ring; an xHCI controller's
 * of rdcuxhci.sys, with its four sections; the header alone; and every
 * refusal of the reader. And the start-failure record, RdcUsbStartFailure
 * (src/include/rdcu_sfr.h; design record 0261): records built by the
 * drivers' own builder, read back by the Tree's reader and said in its
 * words, every refusal of the reader, the builder's rule for clearing,
 * and the steps told from the core's initialisation step.
 */

#include <stdio.h>
#include <string.h>
#define RDCU_SFR_BUILDER
#include "../include/rdcu_sfr.h"
#include "../tree/rdcu_tr_lgx.h"
#include "../tree/rdcu_tr_log.h"
#include "../include/rdculogx.h"
#include "../include/rdculvl.h"
#include "test_harness.h"

static unsigned char img[8192];
static char text[32768];
static TR_U32 imgAt;
static TR_U32 imgEntries;

static void put32(unsigned char *b, TR_U32 o, TR_U32 v)
{
    b[o] = (unsigned char)(v & 0xFFUL);
    b[o + 1] = (unsigned char)((v >> 8) & 0xFFUL);
    b[o + 2] = (unsigned char)((v >> 16) & 0xFFUL);
    b[o + 3] = (unsigned char)((v >> 24) & 0xFFUL);
}

/* A header and room for `entries` directory entries; sections follow. */
static void img_begin(TR_U32 entries)
{
    memset(img, 0, sizeof(img));
    put32(img, RDCU_LGX_H_MAGIC * 4, RDCU_LGX_MAGIC);
    put32(img, RDCU_LGX_H_VERSION * 4, RDCU_LGX_VERSION);
    put32(img, RDCU_LGX_H_HEADER_BYTES * 4, 64);
    put32(img, RDCU_LGX_H_ENTRY_BYTES * 4, 48);
    put32(img, RDCU_LGX_H_ENTRIES * 4, entries);
    put32(img, RDCU_LGX_H_ENTRIES_AT * 4, 64);
    imgEntries = 0;
    imgAt = 64 + entries * 48;
}

/* One section: its entry and its bytes. */
static void img_section(TR_U32 kind, TR_U32 flags, const void *data,
                        TR_U32 bytes)
{
    TR_U32 e = 64 + imgEntries * 48;

    put32(img, e + RDCU_LGX_E_KIND * 4, kind);
    put32(img, e + RDCU_LGX_E_INSTANCE * 4, RDCU_LGX_INSTANCE);
    put32(img, e + RDCU_LGX_E_VERSION * 4, 1);
    put32(img, e + RDCU_LGX_E_FLAGS * 4, flags);
    put32(img, e + RDCU_LGX_E_OFFSET * 4, imgAt);
    put32(img, e + RDCU_LGX_E_BYTES * 4, bytes);
    if (bytes != 0) {
        memcpy(img + imgAt, data, bytes);
    }
    imgAt += (bytes + 3UL) & ~3UL;
    imgEntries++;
}

static TR_U32 img_end(void)
{
    put32(img, RDCU_LGX_H_TOTAL_BYTES * 4, imgAt);
    put32(img, RDCU_LGX_H_NEEDED_BYTES * 4, imgAt);
    return imgAt;
}

static void words(unsigned char *out, const TR_U32 *w, TR_U32 n)
{
    TR_U32 i;

    for (i = 0; i < n; i++) {
        put32(out, i * 4, w[i]);
    }
}

static TR_U32 ehci_image(TR_U32 textFlags, const char *lines)
{
    unsigned char id[36];
    unsigned char cnt[28];
    static const TR_U32 idw[9] = {
        4UL, 0xFFFFFFFFUL, 0x24CD8086UL, 0x0C032010UL, 1UL, 0UL,
        0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL
    };
    static const TR_U32 cw[7] = { 16384UL, 42UL, 0UL, 0UL, 0UL, 5UL, 0UL };

    words(id, idw, 9);
    words(cnt, cw, 7);
    img_begin(3);
    img_section(RDCU_LGX_K_TEXT, textFlags, lines, (TR_U32)strlen(lines));
    img_section(RDCU_LGX_K_COUNTS, 0, cnt, sizeof(cnt));
    img_section(RDCU_LGX_K_CTL_IDENT, 0, id, sizeof(id));
    return img_end();
}

static const char *render(const TR_LGX *x, const char *drv, int lines,
                          const char *at)
{
    TR_TEXT t;

    tr_text_init(&t, text, sizeof(text));
    tr_lgx_text(&t, x, drv, lines, at);
    return text;
}

static void test_scale(void)
{
    static const unsigned long tx[RDCU_LVL_LEVELS] = RDCU_LVL_TABLE_XHCI;
    static const unsigned long tu[RDCU_LVL_LEVELS] = RDCU_LVL_TABLE_USB;

    CHECK_EQ(RDCU_LVL_DEFAULT, 1, "the default is 1");
    CHECK_EQ(tx[0], 0, "off is the ladder's 0");
    CHECK_EQ(tx[1], 3, "normal is the ladder's 3 (port status)");
    CHECK_EQ(tx[2], 4, "diagnostic is the ladder's 4 (addresses)");
    CHECK_EQ(tu[0], 0, "off is UsbDebugLevel 0");
    CHECK_EQ(tu[1], 3, "normal is LOG_DBG");
    CHECK_EQ(tu[2], 4, "diagnostic is LOG_TRACE");
    CHECK_EQ(RDCU_LVL_FROM_LADDER(0), 0, "rung 0 is off");
    CHECK_EQ(RDCU_LVL_FROM_LADDER(1), 1, "rung 1 is normal");
    CHECK_EQ(RDCU_LVL_FROM_LADDER(2), 1, "rung 2 is normal");
    CHECK_EQ(RDCU_LVL_FROM_LADDER(3), 1, "rung 3 is normal");
    CHECK_EQ(RDCU_LVL_FROM_LADDER(4), 2, "rung 4 is diagnostic");
    CHECK(RDCU_LVL_FROM_LADDER(5) > RDCU_LVL_MAX, "rung 5 out of range");
    CHECK_EQ(RDCU_LVL_FROM_STORED(0), 0, "stored 0");
    CHECK_EQ(RDCU_LVL_FROM_STORED(1), 1, "stored 1");
    CHECK_EQ(RDCU_LVL_FROM_STORED(2), 2, "stored 2");
    CHECK_EQ(RDCU_LVL_FROM_STORED(3), 2, "stored 3 read as 2");
    CHECK_EQ(RDCU_LVL_FROM_STORED(0xFFFFFFFFUL), 2, "the largest read as 2");
    CHECK_EQ(tr_lgx_level(4), 2, "tr_lgx_level of rung 4");
    CHECK_EQ(tr_lgx_level(0xFFFFFFFFUL), -1, "no rung");
}

static void test_ehci(void)
{
    TR_LGX x;
    TR_U32 n = ehci_image(0, "usbnt: ehci: 6 ports\nusbnt: second\n");
    const char *s;

    CHECK_EQ(tr_lgx_parse(img, n, &x), 1, "an EHCI answer reads");
    CHECK_EQ(x.Read, 3, "three sections");
    CHECK(x.E[0].Inside && x.E[1].Inside && x.E[2].Inside, "all inside");
    s = render(&x, "rdcuehci", 1, NULL);
    CHECK(strstr(s, "rdcuehci driver log") != NULL, "the heading");
    CHECK(strstr(s, "Controller:  EHCI, PCI 8086:24CD rev 10, running") != NULL,
          "the identity");
    CHECK(strstr(s, "Level:") == NULL, "no level for a core with no ladder");
    CHECK(strstr(s, "16384 bytes, 42 lines") != NULL, "the counts");
    CHECK(strstr(s, "5 older lines given up") != NULL, "the wrapped count");
    CHECK(strstr(s, "usbnt: ehci: 6 ports\r\nusbnt: second\r\n") != NULL,
          "the lines, oldest first, CR LF");
    s = render(&x, "rdcuehci", 0, "USB 2.0 Enhanced Host Controller (RDC)");
    CHECK(strstr(s, "usbnt: ehci") == NULL, "the lines left out");
    CHECK(strstr(s, "shown under USB 2.0 Enhanced Host Controller (RDC)") != NULL,
          "where they are shown");
    CHECK(strstr(s, "Controller:  EHCI") != NULL, "the identity still shown");
    s = render(&x, "rdcuehci", 0, NULL);
    CHECK(strstr(s, "one log for all its controllers.") != NULL,
          "the shared ring said");

    n = ehci_image(RDCU_LGX_S_OFF, "");
    CHECK_EQ(tr_lgx_parse(img, n, &x), 1, "off reads");
    s = render(&x, "rdcuehci", 1, NULL);
    CHECK(strstr(s, "nothing is recorded at this level") != NULL, "off said");
    n = ehci_image(RDCU_LGX_S_BUSY, "");
    tr_lgx_parse(img, n, &x);
    s = render(&x, "rdcuehci", 1, NULL);
    CHECK(strstr(s, "busy") != NULL, "busy said");
    n = ehci_image(RDCU_LGX_S_CUT | RDCU_LGX_S_CUT_BY_MAX, "a\n");
    tr_lgx_parse(img, n, &x);
    s = render(&x, "rdcuehci", 1, NULL);
    CHECK(strstr(s, "older lines were given up") != NULL, "cut said");
    CHECK(strstr(s, "did not fit the answer") != NULL, "cut by max said");
    n = ehci_image(0, "x\001y");
    tr_lgx_parse(img, n, &x);
    s = render(&x, "rdcuehci", 1, NULL);
    CHECK(strstr(s, "x.y\r\n") != NULL, "a control byte as '.', LF added");
    n = ehci_image(0, "one\r\ntwo\n");
    tr_lgx_parse(img, n, &x);
    s = render(&x, "rdcuehci", 1, NULL);
    CHECK(strstr(s, "one\r\ntwo\r\n") != NULL, "a driver's CR dropped, not doubled");
}

static void test_xhci(void)
{
    unsigned char id[36];
    unsigned char ctr[16];
    static const TR_U32 idw[9] = {
        1UL, 0xFFFFFFFFUL, 0x1E318086UL, 0x0C033004UL, 1UL, 0UL, 4UL, 7UL, 1UL
    };
    static const TR_U32 cw[4] = { 3UL, 0UL, 1UL, 0UL };
    unsigned char st[8];
    TR_LGX x;
    TR_U32 n;
    const char *s;

    words(id, idw, 9);
    words(ctr, cw, 4);
    memset(st, 0, sizeof(st));
    img_begin(4);
    img_section(RDCU_LGX_K_CTL_IDENT, 0, id, sizeof(id));
    img_section(RDCU_LGX_K_XHCI_STATE, 0, st, sizeof(st));
    img_section(RDCU_LGX_K_XHCI_COUNTERS, 0, ctr, sizeof(ctr));
    img_section(RDCU_LGX_K_XHCI_NOTES, 0, "port.change=00000001\n", 21);
    put32(img, RDCU_LGX_H_FLAGS * 4, RDCU_LGX_F_NO_TEXT_RING);
    n = img_end();
    CHECK_EQ(tr_lgx_parse(img, n, &x), 1, "an xHCI answer reads");
    s = render(&x, "rdcuxhci", 1, NULL);
    CHECK(strstr(s, "Controller:  xHCI, PCI 8086:1E31 rev 04, running") != NULL,
          "the identity");
    CHECK(strstr(s, "Level:       2 - diagnostic") != NULL,
          "rung 4 shown as level 2");
    CHECK(strstr(s, "value read, 7, was refused") != NULL, "a refused value");
    CHECK(strstr(s, tr_hc_name(0)) != NULL, "counter 0 by its name");
    CHECK(strstr(s, tr_hc_name(2)) != NULL, "counter 2 by its name");
    CHECK(strstr(s, tr_hc_name(1)) == NULL, "a zero counter left out");
    CHECK(strstr(s, "(2 of 4 nonzero.)") != NULL, "the count of nonzero");
    CHECK(strstr(s, "controller's log, oldest first") != NULL, "the notes");
    CHECK(strstr(s, "port.change=00000001\r\n") != NULL, "a note line");
    CHECK(strstr(s, "Text ring") == NULL, "no text ring");
}

static void test_refusals(void)
{
    TR_LGX x;
    TR_U32 n = ehci_image(0, "abc\n");

    CHECK_EQ(tr_lgx_parse(NULL, 64, &x), 0, "no buffer");
    CHECK_EQ(tr_lgx_parse(img, 63, &x), 0, "shorter than the header");
    put32(img, 0, 0x12345678UL);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 0, "another magic");
    n = ehci_image(0, "abc\n");
    put32(img, RDCU_LGX_H_VERSION * 4, 2);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 0, "another version");
    n = ehci_image(0, "abc\n");
    put32(img, RDCU_LGX_H_HEADER_BYTES * 4, 68);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 0, "another header size");
    n = ehci_image(0, "abc\n");
    put32(img, RDCU_LGX_H_ENTRY_BYTES * 4, 44);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 0, "another entry size");
    n = ehci_image(0, "abc\n");
    put32(img, RDCU_LGX_H_ENTRIES * 4, 1000);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 0, "a directory past the total");
    n = ehci_image(0, "abc\n");
    put32(img, RDCU_LGX_H_ENTRIES_AT * 4, 60);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 0, "a directory inside the header");
    n = ehci_image(0, "abc\n");
    put32(img, RDCU_LGX_H_TOTAL_BYTES * 4, 32);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 0, "a total below the header");

    /* a total past what the call returned: the size to ask */
    n = ehci_image(0, "abc\n");
    CHECK_EQ(tr_lgx_parse(img, n - 4, &x), -1, "a total past the answer");
    CHECK_EQ(x.Needed, n, "the size to ask");
    CHECK_EQ(tr_lgx_second_ask(&x), n + TR_LGX_ROOM_BYTES, "the second ask");

    /* the header alone */
    n = ehci_image(0, "abc\n");
    put32(img, RDCU_LGX_H_FLAGS * 4, RDCU_LGX_F_HEADER_ONLY);
    put32(img, RDCU_LGX_H_NEEDED_BYTES * 4, 20000);
    CHECK_EQ(tr_lgx_parse(img, n, &x), -1, "flagged header alone, whatever came");
    CHECK_EQ(tr_lgx_parse(img, 64, &x), -1, "the header alone");
    CHECK_EQ(x.Needed, 20000, "its needed bytes");
    CHECK_EQ(tr_lgx_second_ask(&x), 20000 + TR_LGX_ROOM_BYTES, "asked with room");
    x.Needed = 64;
    CHECK_EQ(tr_lgx_second_ask(&x), 0, "nothing more to ask");
    x.Needed = 0xFFFFFFF0UL;
    CHECK_EQ(tr_lgx_second_ask(&x), TR_LGX_MAX_BYTES, "the bound");

    /* a section outside the answer: read, marked, said */
    n = ehci_image(0, "abc\n");
    put32(img, 64 + RDCU_LGX_E_BYTES * 4, 100000UL);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 1, "a section outside still reads");
    CHECK(!x.E[0].Inside, "marked outside");
    CHECK(strstr(render(&x, "rdcuehci", 1, NULL), "does not hold it whole") != NULL,
          "said");
    n = ehci_image(0, "abc\n");
    put32(img, 64 + RDCU_LGX_E_OFFSET * 4, 70UL);
    tr_lgx_parse(img, n, &x);
    CHECK(!x.E[0].Inside, "a section inside the directory is outside");

    /* a kind not known, passed over and counted */
    n = ehci_image(0, "abc\n");
    put32(img, 64 + 48 + RDCU_LGX_E_KIND * 4, 99UL);
    tr_lgx_parse(img, n, &x);
    CHECK(strstr(render(&x, "rdcuehci", 1, NULL),
                 "1 sections of a kind this tool does not read") != NULL,
          "an unknown kind counted");
    CHECK(strstr(text, "abc\r\n") != NULL, "the rest still read");
}

static void test_names(void)
{
    CHECK(strcmp(tr_lgx_core_name(1), "xHCI") == 0, "core 1");
    CHECK(strcmp(tr_lgx_core_name(2), "UHCI") == 0, "core 2");
    CHECK(strcmp(tr_lgx_core_name(3), "OHCI") == 0, "core 3");
    CHECK(strcmp(tr_lgx_core_name(4), "EHCI") == 0, "core 4");
    CHECK(strcmp(tr_lgx_core_name(9), "unknown") == 0, "another");
}

/* ---- the start-failure record (design record 0261) ---------------------- */

static unsigned char sfr[RDCU_SFR_BYTES + 16];

static void sfr_in(RDCU_SFR_IN *in, unsigned long drv, unsigned long step)
{
    memset(in, 0, sizeof(*in));
    in->Driver = drv;
    in->DriverVersion = 0x00010800UL;
    in->Step = step;
    in->Status = 0xC000009AUL;
    in->Attempt = 1;
}

static const char *sfr_render(const TR_SFR *x)
{
    TR_TEXT t;

    tr_text_init(&t, text, sizeof(text));
    tr_sfr_text(&t, x);
    return text;
}

/* Run the driver's start and record routes with a synthetic PCI function,
 * registry value and door. The driver still makes each record decision. */
#include "ehci_start_failure_types.h"
typedef unsigned char UCHAR, *PUCHAR, BOOLEAN, KIRQL;
typedef unsigned short USHORT, WCHAR;
typedef unsigned long ULONG, ULONG_PTR;
typedef long NTSTATUS, LONG;
typedef void *HANDLE, *PVOID;
typedef WCHAR *PWSTR;
typedef struct { ULONG LowPart; LONG HighPart; } PHYSICAL_ADDRESS;
struct _CM_RESOURCE_LIST;
typedef struct {
    struct {
        struct {
            struct _CM_RESOURCE_LIST *AllocatedResources;
            struct _CM_RESOURCE_LIST *AllocatedResourcesTranslated;
        } StartDevice;
    } Parameters;
} IO_STACK_LOCATION, *PIO_STACK_LOCATION;
typedef struct {
    struct { ULONG Status; ULONG_PTR Information; } IoStatus;
    IO_STACK_LOCATION Stack;
} IRP, *PIRP;
typedef struct { const WCHAR *Buffer; } UNICODE_STRING;
#define TRUE 1
#define FALSE 0
#define NTAPI
#define NT_SUCCESS(s) ((s) >= 0)
#define STATUS_SUCCESS 0L
#define STATUS_IO_TIMEOUT ((NTSTATUS)0xC00000B5UL)
#define RDCU_EHCI_HC_MAX 8
#define RDCU_EHCI_HB_REMOVE 2
#define RDCU_EHCI_D0 1
#define RDCU_EHCI_TAKE_OVER_HOLD(ext) 0
#define BusRelations 0
#define IO_NO_INCREMENT 0
#define STATUS_UNSUCCESSFUL ((NTSTATUS)0xC0000001UL)
#define STATUS_NO_SUCH_DEVICE ((NTSTATUS)0xC000000EUL)
#define STATUS_INSUFFICIENT_RESOURCES ((NTSTATUS)0xC000009AUL)
#define STATUS_DEVICE_CONFIGURATION_ERROR ((NTSTATUS)0xC0000182UL)
#define RDCU_WINDOW_NONE 0
#define RDCU_WINDOW_MEMORY 1
#define RDCU_WINDOW_IO 2
#define RDCU_EHCI_HS_CREATED 0
#define RDCU_EHCI_TAG 0
#define LOG_ERR 0
#define LOG_INFO 1
#define NonPagedPool 0
#define MmNonCached 0
#define REG_NONE 0
#define REG_BINARY 3
#define PLUGPLAY_REGKEY_DRIVER 1
#define KEY_READ 1
#define KEY_WRITE 2
#define RTL_REGISTRY_HANDLE 1
#define RTL_QUERY_REGISTRY_REQUIRED 1
#define RTL_QUERY_REGISTRY_NOEXPAND 2
#define UsbMemSet memset
#define RtlZeroMemory(p, n) memset(p, 0, n)

typedef struct {
    NTSTATUS (*QueryRoutine)(PWSTR, ULONG, PVOID, ULONG, PVOID, PVOID);
    ULONG Flags;
    PWSTR Name;
    PVOID EntryContext;
} RTL_QUERY_REGISTRY_TABLE;

enum {
    CmResourceTypePort = 1, CmResourceTypeInterrupt = 2,
    CmResourceTypeMemory = 3, CmResourceTypeDeviceSpecific = 5
};
typedef struct {
    UCHAR Type;
    UCHAR ShareDisposition;
    USHORT Flags;
    union {
        struct { ULONG Level, Vector, Affinity; } Interrupt;
        struct { PHYSICAL_ADDRESS Start; ULONG Length; } Memory, Port;
        struct { ULONG DataSize, Reserved1, Reserved2; } DeviceSpecificData;
    } u;
} CM_PARTIAL_RESOURCE_DESCRIPTOR;
typedef struct {
    USHORT Version, Revision;
    ULONG Count;
    CM_PARTIAL_RESOURCE_DESCRIPTOR PartialDescriptors[1];
} CM_PARTIAL_RESOURCE_LIST, *PCM_PARTIAL_RESOURCE_LIST;
typedef struct {
    ULONG InterfaceType, BusNumber;
    CM_PARTIAL_RESOURCE_LIST PartialResourceList;
} CM_FULL_RESOURCE_DESCRIPTOR;
typedef struct _CM_RESOURCE_LIST {
    ULONG Count;
    CM_FULL_RESOURCE_DESCRIPTOR List[1];
} CM_RESOURCE_LIST, *PCM_RESOURCE_LIST;

#define CM_RESOURCE_INTERRUPT_LATCHED 1
#define CmResourceShareShared 3
typedef ULONG KAFFINITY;
typedef enum { LevelSensitive, Latched } KINTERRUPT_MODE;

struct RdcuHost;
typedef struct {
    struct RdcuHost *Host;
    PHYSICAL_ADDRESS MmioTranslated;
    ULONG HcsParams, HcType, WinKind, MmioRaw, MmioLen, Slot;
    ULONG PciId, PciRev, PciClass, FirstCmd;
    UCHAR PciBus, PciDev, PciFn;
    BOOLEAN PciKnown, FirstCmdValid;
    BOOLEAN IntLineRefused, IntLineRequired, IntDxDropped;
    BOOLEAN Started, Removed, PowerFailed;
    NTSTATUS IntConnectFailure;
    LONG TakeOverPending;
    ULONG DState;
    PVOID RootHub;
    ULONG SfrAttempts, SfrIntFlags, SfrIntLevel, SfrIntVector;
    ULONG IrqPreference;
    BOOLEAN IntGranted, IntMessage, IntShared;
    ULONG IntVector;
    KIRQL IntIrql;
    KAFFINITY IntAffinity;
    KINTERRUPT_MODE IntMode;
    void *Pdo;
    RDCU_EHCI_GATE Gate;
    int DoorLock, LinkMade, AliasMade, IfaceOn;
    ULONG FdoSerial, LinkIndex, AliasIndex, LinkChars;
    WCHAR LinkName[1];
} RDCU_EHCI_EXT, *PRDCU_EHCI_EXT;

struct RdcuHost {
    PRDCU_EHCI_EXT Fdo;
    ULONG Number, State, WindowLen, Ports;
    UCHAR Bus, Dev, Fn;
    int Lock, DmaKept;
    void *Window, *Ctl;
};
typedef struct { ULONG Vendor, Device, Class, Revision; } RDCU_PCI_ID;
typedef int RDCU_STATUS;
typedef ULONG RDCU_U32;
#define RDCU_OK 0
#define RDCU_E_CANCELLED (-4)
#define USB_OK 0
#define USB_ERR_NODEV RDCU_EHCI_R_NODEV

enum {
    START_OK, START_LOCATE, START_HEADER, START_ALLOC,
    START_MAP, START_PROBE, START_CREATE, START_CONTROLLER, START_CONNECT,
    START_GONE, START_CANCELLED
};

#define RAM_HEADER 0xC0010020UL
static struct RdcuHost hostState;
static ULONG mappedWindow[1024];
static const ULONG unusedWindow[1024];
static unsigned unmapCalls;
static unsigned failAt, disableTypes, recordBytes, recordWrites;
static unsigned handBacks, doorNames, symbolicNames, createCalls, startCalls;
static BOOLEAN stopGone;
static int vmm, OnNt, amd756;
static unsigned descriptorReads;
static ULONG coexVerdict, ownedSlot;
static NTSTATUS lowerStatus;
static int CoreRequest, coreEntered, coreLeaves, RdcuEhciWorkerEvent;
static ULONG VmmInitState, irqSetting;
static int coreHeld, rootHubs, stateChanges, relationChanges, ownedLeaves, ownedSweeps, destroys;
static PRDCU_EHCI_EXT Fdos[RDCU_EHCI_HC_MAX];
static const char DoorStem[] = "HCD";
static unsigned char recordData[RDCU_SFR_BYTES];

static void UsbLog(int level, const char *format, ...)
{
    (void)level;
    (void)format;
}

static NTSTATUS IoOpenDeviceRegistryKey(PVOID pdo, ULONG which, ULONG access, HANDLE *key)
{
    (void)pdo; (void)which; (void)access;
    *key = recordData;
    return STATUS_SUCCESS;
}

static NTSTATUS RtlQueryRegistryValues(ULONG flags, PWSTR key, RTL_QUERY_REGISTRY_TABLE *table,
                                       PVOID context, PVOID environment)
{
    (void)flags; (void)key; (void)environment;
    return table->QueryRoutine(table->Name, recordBytes ? REG_BINARY : REG_NONE,
                               recordData, recordBytes, context, table->EntryContext);
}

static void RtlInitUnicodeString(UNICODE_STRING *name, const WCHAR *value)
{
    name->Buffer = value;
}

static NTSTATUS ZwSetValueKey(HANDLE key, UNICODE_STRING *name, ULONG title,
                              ULONG type, PVOID value, ULONG bytes)
{
    (void)name; (void)title;
    CHECK(key == recordData && type == REG_BINARY && bytes == sizeof(recordData),
          "write the binary record to the driver key");
    memcpy(recordData, value, bytes);
    recordBytes = bytes;
    recordWrites++;
    return STATUS_SUCCESS;
}

static void ZwClose(HANDLE key) { (void)key; }
static void KeInitializeSpinLock(int *lock) { *lock = 0; }
static void KeAcquireSpinLock(int *lock, KIRQL *irql) { *lock = 1; *irql = 0; }
static void KeReleaseSpinLock(int *lock, KIRQL irql) { (void)irql; *lock = 0; }
static void DoorCtrlNames(PRDCU_EHCI_EXT ext) { doorNames++; ext->LinkMade = TRUE; }
static void DoorSymbolicName(PVOID pdo, const WCHAR *name, ULONG chars)
{
    (void)pdo; (void)name; (void)chars;
    symbolicNames++;
}

static int RdcuPlatIsVmm(void) { return vmm; }
static NTSTATUS Complete(PIRP irp, NTSTATUS status, ULONG_PTR information)
{
    irp->IoStatus.Status = (ULONG)status;
    irp->IoStatus.Information = information;
    return status;
}

static ULONG RdcuEhciWindowType(ULONG kind)
{
    return kind == RDCU_WINDOW_IO ? RDCU_EHCI_HC_UHCI : RDCU_EHCI_HC_EHCI;
}

static int RdcuEhciLocate(ULONG raw, ULONG kind, UCHAR *bus, UCHAR *dev, UCHAR *fn, ULONG *type)
{
    (void)raw;
    *bus = 0; *dev = 1; *fn = 0;
    *type = amd756 ? RDCU_EHCI_HC_OHCI : RdcuEhciWindowType(kind);
    return failAt != START_LOCATE;
}

static ULONG RdcuEhciCfgHeader(UCHAR bus, UCHAR dev, UCHAR fn, UCHAR *hdr, ULONG size)
{
    (void)bus; (void)dev; (void)fn;
    memset(hdr, 0, size);
    if (amd756) {
        hdr[0] = 0x22; hdr[1] = 0x10;
        hdr[2] = 0x0C; hdr[3] = 0x74;
    }
    return failAt == START_HEADER ? 0 : size;
}

static ULONG RdcuEhciOsSetting(const char *name, ULONG fallback)
{
    (void)fallback;
    return strcmp(name, "RdcUsbInterruptMode") == 0 ? irqSetting : disableTypes;
}

static ULONG RdcuEhciOsIrqPreference(ULONG type) { (void)type; return 0; }
static const char *TypeName(ULONG type) { (void)type; return "controller"; }
static PVOID ExAllocatePoolWithTag(int pool, size_t size, ULONG tag)
{
    (void)pool; (void)size; (void)tag;
    return failAt == START_ALLOC ? NULL : &hostState;
}
static void ExFreePool(PVOID ptr) { (void)ptr; }
/* The kernel keeps no address bit above 4 GB. */
static PHYSICAL_ADDRESS mapAsked;
static PVOID MmMapIoSpace(PHYSICAL_ADDRESS address, ULONG size, int cache)
{
    (void)size; (void)cache;
    mapAsked = address;
    return failAt == START_MAP ? NULL : mappedWindow;
}
static void MmUnmapIoSpace(PVOID window, ULONG size)
{
    CHECK(window == mappedWindow, "unmap the mapped window");
    CHECK_EQ(size, sizeof(mappedWindow), "unmap the original length");
    unmapCalls++;
}
static PHYSICAL_ADDRESS MmGetPhysicalAddress(PVOID va)
{
    PHYSICAL_ADDRESS at = mapAsked;

    at.LowPart += (ULONG)((UCHAR *)va - (UCHAR *)mappedWindow);
    at.HighPart = 0;
    return at;
}
#include "rdcumap.h"
static RDCU_STATUS RdcuCtlCreate(struct RdcuHost *host, const RDCU_PCI_ID *id, void **ctl)
{
    (void)host; (void)id; (void)ctl;
    createCalls++;
    return failAt == START_CREATE ? -2 : RDCU_OK;
}
static ULONG RdcuSvcRegRead32(PVOID window, ULONG offset)
{
    CHECK(window == mappedWindow, "read the mapped window");
    if (amd756) {
        CHECK(offset == 0 || offset == 0x48, "read the OHCI revision or HcRhDescriptorA");
        if (offset == 0) {
            return 0x10UL;
        }
        return descriptorReads++ == 0 ? 0x80000004UL : 4;
    }
    CHECK((offset & 3) == 0 && offset <= 0x60, "read the EHCI window's registers");
    if (offset == 0) {
        return failAt == START_PROBE ? RAM_HEADER : 0x01000020UL;
    }
    /* HCSPARAMS of four ports, HCCPARAMS, USBSTS halted, the rest 0 */
    return offset == 4 ? 4 : offset == 8 ? 0x6871UL : offset == 0x24 ? 0x1000UL : 0;
}
static ULONG RootPorts(PRDCU_EHCI_EXT ext) { (void)ext; return 4; }
static int HcStart(PRDCU_EHCI_EXT ext)
{
    startCalls++;
    ext->IntConnectFailure = failAt == START_CONNECT ? STATUS_UNSUCCESSFUL : STATUS_SUCCESS;
    if (failAt == START_GONE) {
        return USB_ERR_NODEV;
    }
    if (failAt == START_CANCELLED) {
        return RDCU_E_CANCELLED;
    }
    return failAt == START_CONTROLLER || failAt == START_CONNECT ? -3 : USB_OK;
}
static RDCU_STATUS RdcuCtlBiosReturn(PVOID ctl, RDCU_U32 *outcome)
{
    (void)ctl;
    *outcome = 0;
    handBacks++;
    return RDCU_OK;
}

static PIO_STACK_LOCATION IoGetCurrentIrpStackLocation(PIRP irp) { return &irp->Stack; }
static ULONG RdcuCoexLook(ULONG nt, NTSTATUS *status)
{
    (void)nt;
    *status = STATUS_SUCCESS;
    return coexVerdict;
}
static int RdcuCoexTakes(ULONG verdict) { return verdict == 0; }
static const char *RdcuCoexWhy(ULONG verdict) { (void)verdict; return "coexistence"; }
static NTSTATUS ForwardAndWait(PRDCU_EHCI_EXT ext, PIRP irp)
{
    (void)ext; (void)irp;
    return lowerStatus;
}
static int CoreEnter(int request)
{
    (void)request;
    coreHeld = coreEntered;
    return coreEntered;
}

static void CoreLeave(void)
{
    CHECK(coreHeld, "leave only a held core gate");
    coreHeld = 0;
    coreLeaves++;
}
static ULONG RdcuEhciOwnedJoin(ULONG raw, ULONG length, PHYSICAL_ADDRESS translated, ULONG kind)
{
    (void)raw; (void)length; (void)translated; (void)kind;
    return ownedSlot;
}

static LONG InterlockedExchange(LONG *word, LONG value)
{
    LONG old = *word;

    *word = value;
    return old;
}

static LONG InterlockedCompareExchange(LONG *word, LONG value, LONG expected)
{
    LONG old = *word;

    if (old == expected) {
        *word = value;
    }
    return old;
}

static void RdcuEhciOwnedLeaveSlot(ULONG slot)
{
    CHECK(coreHeld && slot == ownedSlot && Fdos[slot - 1] != NULL &&
          Fdos[slot - 1]->Host == NULL, "withdraw the owned row after core cleanup");
    ownedLeaves++;
}

static void RdcuEhciOwnedSweepAll(void) { ownedSweeps++; }
static void RdcuEhciOsReadConfig(PVOID pdo) { (void)pdo; }
static void RdcuEhciOsReadOwn(void) {}
static int RdcuEhciTakeOverWait(int isVmm, ULONG state, ULONG hold)
{
    (void)hold;
    return isVmm && state == 0;
}

static void KeSetEvent(int *event, int boost, int wait)
{
    (void)event; (void)boost; (void)wait;
}

static void PowerAtStart(PRDCU_EHCI_EXT ext)
{
    CHECK(coreHeld, "power initializes under the core gate");
    ext->DState = RDCU_EHCI_D0;
    ext->PowerFailed = FALSE;
}

static void RootHubCreate(PRDCU_EHCI_EXT ext)
{
    ext->RootHub = ext;
    rootHubs++;
}

static void IoInvalidateDeviceRelations(PVOID pdo, int kind)
{
    (void)pdo; (void)kind;
    relationChanges++;
}

static void IoInvalidateDeviceState(PVOID pdo)
{
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)pdo;

    CHECK(ext->PowerFailed && ext->Host == NULL, "report the deferred failure after core cleanup");
    stateChanges++;
}

static void DoorCtrlOpen(PRDCU_EHCI_EXT ext);

static void RdcuEhciDoorCtrlStart(PRDCU_EHCI_EXT ext)
{
    ext->IfaceOn = TRUE;
    DoorCtrlNames(ext);
    DoorCtrlOpen(ext);
}

static void RdcuEhciDoorCtrlStop(PRDCU_EHCI_EXT ext) { ext->IfaceOn = FALSE; }
static int RdcuEhciStopGone(int gone, ULONG state) { return gone || state != RDCU_EHCI_D0; }
static int HcStop(PRDCU_EHCI_EXT ext, BOOLEAN gone)
{
    (void)ext;
    stopGone = gone;
    return USB_OK;
}
static int HcRelease(PRDCU_EHCI_EXT ext) { (void)ext; return USB_OK; }
static void CoreKeepIf(PRDCU_EHCI_EXT ext, const char *what, int answer)
{
    (void)ext; (void)what; (void)answer;
}

static int windowOpenOwed;

static void RdcuCtlDestroy(PVOID ctl)
{
    (void)ctl;
    destroys++;
    windowOpenOwed = 1;
}

/* CoreRemove opens the host's register window once the core is gone. */
static void RdcuEhciOsWindowClose(struct RdcuHost *host, BOOLEAN closed)
{
    CHECK(host != NULL && !closed && windowOpenOwed, "open the window only after the destroy");
    windowOpenOwed = 0;
}

static void CoreRemove(PRDCU_EHCI_EXT ext, BOOLEAN gone, int point);

#include "ehci_start_failure.h"

static void test_ehci_start_failure(void)
{
    static const struct {
        unsigned failure;
        ULONG step, status, detail;
    } cases[] = {
        { START_LOCATE, RDCU_SFR_STEP_OTHER, STATUS_NO_SUCH_DEVICE, RDCU_SFR_AT_PCI },
        { START_HEADER, RDCU_SFR_STEP_OTHER, STATUS_NO_SUCH_DEVICE, RDCU_SFR_AT_PCI },
        { START_ALLOC, RDCU_SFR_STEP_OTHER, STATUS_INSUFFICIENT_RESOURCES, RDCU_SFR_AT_STATE },
        { START_MAP, RDCU_SFR_STEP_MAP, STATUS_INSUFFICIENT_RESOURCES, 0 },
        { START_PROBE, RDCU_SFR_STEP_WINDOW, STATUS_DEVICE_CONFIGURATION_ERROR, RAM_HEADER },
        { START_CREATE, RDCU_SFR_STEP_CAPS, STATUS_DEVICE_CONFIGURATION_ERROR, (ULONG)-2 },
        { START_CONTROLLER, RDCU_SFR_STEP_CONTROLLER, STATUS_DEVICE_CONFIGURATION_ERROR, (ULONG)-3 },
        { START_GONE, RDCU_SFR_STEP_CONTROLLER, STATUS_DEVICE_CONFIGURATION_ERROR, (ULONG)USB_ERR_NODEV },
        { START_CANCELLED, RDCU_SFR_STEP_CONTROLLER, STATUS_DEVICE_CONFIGURATION_ERROR, (ULONG)RDCU_E_CANCELLED }
    };
    struct {
        CM_RESOURCE_LIST List;
        ULONG Payload;
        CM_FULL_RESOURCE_DESCRIPTOR Next;
    } raw;
    CM_RESOURCE_LIST translated;
    RDCU_EHCI_EXT ext;
    IRP irp;
    TR_SFR rec;
    unsigned i, writes, starts, creates;

    memset(&ext, 0, sizeof(ext));
    memset(&irp, 0, sizeof(irp));
    memset(&raw, 0, sizeof(raw));
    memset(&translated, 0, sizeof(translated));
    raw.List.Count = 2;
    raw.List.List[0].PartialResourceList.Count = 1;
    raw.List.List[0].PartialResourceList.PartialDescriptors[0].Type = CmResourceTypeDeviceSpecific;
    raw.List.List[0].PartialResourceList.PartialDescriptors[0].u.DeviceSpecificData.DataSize = sizeof(raw.Payload);
    raw.Next.PartialResourceList.Count = 1;
    raw.Next.PartialResourceList.PartialDescriptors[0].Type = CmResourceTypeInterrupt;
    raw.Next.PartialResourceList.PartialDescriptors[0].u.Interrupt.Level = 11;
    translated.Count = 1;
    translated.List[0].PartialResourceList.Count = 1;
    translated.List[0].PartialResourceList.PartialDescriptors[0].Type = CmResourceTypeInterrupt;
    translated.List[0].PartialResourceList.PartialDescriptors[0].u.Interrupt.Vector = 43;
    StartInterruptGrant(&ext, &raw.List, &translated);

    ext.WinKind = RDCU_WINDOW_MEMORY;
    ext.MmioRaw = 0xF7F00000UL;
    ext.MmioLen = 4096;
    ext.Slot = 1;
    ext.DState = RDCU_EHCI_D0;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        unsigned unmaps = unmapCalls;
        unsigned backs = handBacks;

        failAt = cases[i].failure;
        creates = createCalls;
        starts = startCalls;
        CHECK(!CoreAdd(&ext), "CoreAdd reports the start failure");
        if (failAt == START_CONTROLLER || failAt == START_GONE || failAt == START_CANCELLED) {
            CHECK_EQ(handBacks - backs, failAt == START_GONE ? 0 : 1,
                     "only present failed starts reach firmware return");
            CHECK_EQ(stopGone, failAt == START_GONE, "CoreRemove stops a gone start as gone");
            CHECK(ext.Host == NULL && unmapCalls == unmaps + 1, "failed start drops its host and window");
        }
        if (failAt == START_PROBE) {
            CHECK_EQ(createCalls, creates, "probe refusal never creates a controller");
            CHECK_EQ(startCalls, starts, "probe refusal never starts a controller");
            CHECK_EQ(handBacks, backs, "probe refusal never hands back a controller");
            CHECK_EQ(unmapCalls, unmaps + 1, "probe refusal unmaps once");
            CHECK(ext.Host == NULL, "probe refusal leaves no host");
            CHECK(memcmp(mappedWindow, unusedWindow, sizeof(mappedWindow)) == 0,
                  "probe refusal leaves the mapped window unwritten");
        }
        CHECK(tr_sfr_parse(recordData, recordBytes, &rec), "read the actual CoreAdd record");
        CHECK_EQ(rec.Driver, RDCU_SFR_DRV_EHCI, "EHCI driver");
        CHECK_EQ(rec.Step, cases[i].step, "CoreAdd failure step");
        CHECK_EQ(rec.Status, cases[i].status, "CoreAdd status");
        CHECK_EQ(rec.Detail, cases[i].detail, "CoreAdd detail");
        CHECK_EQ(rec.Attempt, i + 1, "count successive failures");
        CHECK_EQ(rec.Flags, RDCU_SFR_F_MEMORY | RDCU_SFR_F_INTERRUPT, "window and line grant");
        CHECK_EQ(rec.BarLow, ext.MmioRaw, "raw window");
        CHECK_EQ(rec.BarLength, ext.MmioLen, "window length");
        CHECK_EQ(rec.IntLevel, 11, "raw line in second full resource descriptor");
        CHECK_EQ(rec.IntVector, 43, "translated vector");
    }

    /* A translated window this kernel maps elsewhere. */
    {
        unsigned unmaps = unmapCalls;

        failAt = START_OK;
        creates = createCalls;
        ext.MmioTranslated.LowPart = 0x01100000UL;
        ext.MmioTranslated.HighPart = 0x60;
        CHECK(!CoreAdd(&ext) && ext.Host == NULL, "a window mapped elsewhere fails the start");
        CHECK_EQ(unmapCalls, unmaps + 1, "and is given back");
        CHECK_EQ(createCalls, creates, "before the core sees it");
        CHECK(tr_sfr_parse(recordData, recordBytes, &rec), "read its record");
        CHECK_EQ(rec.Step, RDCU_SFR_STEP_MAP, "mapping step");
        CHECK_EQ(rec.Status, STATUS_DEVICE_CONFIGURATION_ERROR, "mapping status");
        CHECK_EQ(rec.Detail, RDCU_SFR_AT_BAR_HIGH, "mapping detail");
        CHECK(rec.BarHigh == 0x60UL && rec.BarLow == 0x01100000UL, "the translated address");
        ext.MmioTranslated.LowPart = 0;
        ext.MmioTranslated.HighPart = 0;
    }

    raw.Next.PartialResourceList.PartialDescriptors[0].Flags = CM_RESOURCE_INTERRUPT_MESSAGE;
    raw.Next.PartialResourceList.PartialDescriptors[0].u.Interrupt.Level = 0x00080000UL;
    /* A rejected window can still carry an interrupt grant on its own. */
    irp.Stack.Parameters.StartDevice.AllocatedResources = &raw.List;
    irp.Stack.Parameters.StartDevice.AllocatedResourcesTranslated = &translated;
    vmm = 1;
    CHECK_EQ((ULONG)FdoStart(&ext, &irp), (ULONG)STATUS_DEVICE_CONFIGURATION_ERROR,
             "start failure returned on VMM");
    CHECK(ext.Gate.Open && !ext.IfaceOn && doorNames == 1 && symbolicNames == 1,
          "the failed start opens and names the VMM door without an interface");
    CHECK_EQ(ext.DoorLock, 0, "failed-start door releases the lock");
    CHECK(tr_sfr_parse(recordData, recordBytes, &rec), "read FdoStartFailed record");
    CHECK_EQ(rec.Step, RDCU_SFR_STEP_RES_NO_MEMORY, "unusable window step");
    CHECK_EQ(rec.Status, (ULONG)STATUS_DEVICE_CONFIGURATION_ERROR, "recorded start failure");
    CHECK_EQ(rec.Detail, RDCU_EHCI_PICK_NONE, "window selection verdict");
    CHECK_EQ(rec.Flags, RDCU_SFR_F_INTERRUPT | RDCU_SFR_F_MESSAGE, "message grant without a window");
    CHECK_EQ(rec.IntLevel, 8, "raw message count");
    CHECK_EQ(rec.IntVector, 43, "first translated message vector");

    StartInterruptGrant(&ext, &raw.List, NULL);
    CHECK_EQ(ext.SfrIntVector, 0, "no translated vector");
    translated.List[0].PartialResourceList.PartialDescriptors[0].Flags = CM_RESOURCE_INTERRUPT_MESSAGE;
    StartInterruptGrant(&ext, NULL, &translated);
    CHECK_EQ(ext.SfrIntFlags, RDCU_SFR_F_INTERRUPT | RDCU_SFR_F_MESSAGE, "translated-only message grant");
    CHECK_EQ(ext.SfrIntLevel, 0, "no raw count");
    CHECK_EQ(ext.SfrIntVector, 43, "translated-only vector");
    vmm = 0;
    ext.Gate.Open = 0;
    lowerStatus = STATUS_NO_SUCH_DEVICE;
    irp.IoStatus.Information = 17;
    CHECK_EQ((ULONG)FdoStart(&ext, &irp), (ULONG)STATUS_NO_SUCH_DEVICE,
             "lower driver's status returned");
    CHECK_EQ(irp.IoStatus.Status, (ULONG)STATUS_NO_SUCH_DEVICE, "lower driver's status completed");
    CHECK_EQ(irp.IoStatus.Information, 17, "lower driver's information preserved");
    CHECK(!ext.Gate.Open && doorNames == 1 && symbolicNames == 1, "NT failure leaves the door closed");
    CHECK(tr_sfr_parse(recordData, recordBytes, &rec) && rec.Step == RDCU_SFR_STEP_LOWER,
          "lower driver's refusal recorded");
    CHECK_EQ(rec.Flags, RDCU_SFR_F_INTERRUPT | RDCU_SFR_F_MESSAGE, "lower refusal grant flags");
    CHECK_EQ(rec.IntLevel, 8, "lower refusal raw message count");
    CHECK_EQ(rec.IntVector, 43, "lower refusal translated vector");

    coexVerdict = 2;
    CHECK_EQ((ULONG)FdoStart(&ext, &irp), (ULONG)STATUS_DEVICE_CONFIGURATION_ERROR,
             "coexistence refusal comes before forwarding");
    CHECK(tr_sfr_parse(recordData, recordBytes, &rec) && rec.Step == RDCU_SFR_STEP_REFUSED &&
          rec.Detail == coexVerdict, "coexistence refusal recorded");
    CHECK_EQ(rec.Flags, RDCU_SFR_F_INTERRUPT | RDCU_SFR_F_MESSAGE, "coexistence refusal grant flags");
    CHECK_EQ(rec.IntLevel, 8, "coexistence refusal raw message count");
    CHECK_EQ(rec.IntVector, 43, "coexistence refusal translated vector");

    coexVerdict = 0;
    lowerStatus = STATUS_SUCCESS;
    irp.Stack.Parameters.StartDevice.AllocatedResources = NULL;
    irp.Stack.Parameters.StartDevice.AllocatedResourcesTranslated = NULL;
    CHECK_EQ((ULONG)FdoStart(&ext, &irp), (ULONG)STATUS_DEVICE_CONFIGURATION_ERROR, "no start resources");
    CHECK(tr_sfr_parse(recordData, recordBytes, &rec) && rec.Step == RDCU_SFR_STEP_RES_NONE &&
          rec.Detail == RDCU_EHCI_PICK_NONE && !rec.Flags && !rec.IntLevel && !rec.IntVector,
          "absent resource lists clear the previous grant");

    raw.List.List[0].PartialResourceList.PartialDescriptors[0].Type = CmResourceTypeMemory;
    raw.List.List[0].PartialResourceList.PartialDescriptors[0].u.Memory.Start.LowPart = 0xF7F00000UL;
    raw.List.List[0].PartialResourceList.PartialDescriptors[0].u.Memory.Length = 4096;
    translated.List[0].PartialResourceList.PartialDescriptors[0] =
        raw.List.List[0].PartialResourceList.PartialDescriptors[0];
    raw.List.Count = 1;
    irp.Stack.Parameters.StartDevice.AllocatedResources = &raw.List;
    irp.Stack.Parameters.StartDevice.AllocatedResourcesTranslated = &translated;
    translated.List[0].PartialResourceList.PartialDescriptors[0].u.Memory.Start.HighPart = 2;
    translated.List[0].PartialResourceList.PartialDescriptors[0].u.Memory.Start.LowPart = 0x12345000UL;
    vmm = 1;
    CHECK_EQ((ULONG)FdoStart(&ext, &irp), (ULONG)STATUS_DEVICE_CONFIGURATION_ERROR,
             "VMM refuses translated memory above 4 GB before entering the core");
    CHECK(tr_sfr_parse(recordData, recordBytes, &rec), "read translated window refusal");
    CHECK_EQ(rec.Step, RDCU_SFR_STEP_RES_NO_MEMORY, "translated window refusal step");
    CHECK_EQ(rec.Detail, RDCU_EHCI_PICK_HIGH, "translated window refusal verdict");
    CHECK_EQ(rec.Flags, RDCU_SFR_F_MEMORY, "translated window refusal flags");
    CHECK_EQ(rec.BarHigh, 2, "recorded translated high part");
    CHECK_EQ(rec.BarLow, 0x12345000UL, "recorded translated low part");
    CHECK_EQ(rec.BarLength, 4096, "recorded translated window length");
    vmm = 0;
    CHECK_EQ((ULONG)FdoStart(&ext, &irp), (ULONG)STATUS_IO_TIMEOUT,
             "NT accepts the same translated window and reaches the core gate");
    CHECK_EQ(ext.MmioTranslated.HighPart, 2, "NT retains the translated high part");
    translated.List[0].PartialResourceList.PartialDescriptors[0].u.Memory.Start.HighPart = 0;
    translated.List[0].PartialResourceList.PartialDescriptors[0].u.Memory.Start.LowPart = 0xF7F00000UL;
    CHECK_EQ((ULONG)FdoStart(&ext, &irp), (ULONG)STATUS_IO_TIMEOUT, "core gate timeout");
    CHECK(tr_sfr_parse(recordData, recordBytes, &rec) && rec.Step == RDCU_SFR_STEP_OTHER &&
          rec.Detail == RDCU_SFR_AT_BUSY && rec.Flags == RDCU_SFR_F_MEMORY, "gate timeout recorded");
    coreEntered = 1;
    CHECK_EQ((ULONG)FdoStart(&ext, &irp), (ULONG)STATUS_INSUFFICIENT_RESOURCES, "no slot");
    CHECK(tr_sfr_parse(recordData, recordBytes, &rec) && rec.Step == RDCU_SFR_STEP_OTHER &&
          rec.Detail == RDCU_SFR_AT_SLOTS && rec.Flags == RDCU_SFR_F_MEMORY && coreLeaves == 1,
          "slot failure recorded after releasing the core gate");

    CHECK(RdcuEhciTypeDisabled(RDCU_EHCI_HC_UHCI, 1) &&
          RdcuEhciTypeDisabled(RDCU_EHCI_HC_OHCI, 2) &&
          RdcuEhciTypeDisabled(RDCU_EHCI_HC_EHCI, 4), "each disable bit applies to its controller type");
    CHECK(!RdcuEhciTypeDisabled(RDCU_EHCI_HC_UHCI, 6) &&
          !RdcuEhciTypeDisabled(RDCU_EHCI_HC_OHCI, 5) &&
          !RdcuEhciTypeDisabled(RDCU_EHCI_HC_EHCI, 3) &&
          !RdcuEhciTypeDisabled(3, 7), "other bits and unknown controller types");
    failAt = START_OK;
    disableTypes = 4;
    writes = recordWrites;
    creates = createCalls;
    starts = startCalls;
    translated.List[0].PartialResourceList.PartialDescriptors[0].Type = CmResourceTypeInterrupt;
    translated.List[0].PartialResourceList.PartialDescriptors[0].u.Interrupt.Vector = 43;
    StartInterruptGrant(&ext, NULL, &translated);
    CoreAdd(&ext);
    CHECK(recordWrites == writes + 1 && createCalls == creates && startCalls == starts && ext.Host == NULL,
          "the disabled type clears the record without taking the controller");
    CHECK(tr_sfr_parse(recordData, recordBytes, &rec) && !tr_sfr_failed(&rec),
          "a disabled controller leaves a cleared record");
    CHECK(!rec.Flags && !rec.IntLevel && !rec.IntVector && !rec.Attempt && !ext.SfrAttempts,
          "clear resets attempts and omits the grants");
    CoreAdd(&ext);
    CHECK_EQ(recordWrites, writes + 1, "already cleared value is left alone");
    recordBytes = 0;
    CoreAdd(&ext);
    CHECK_EQ(recordWrites, writes + 1, "absent value stays absent");
    disableTypes = 3;
    CoreAdd(&ext);
    CHECK_EQ(startCalls, starts + 1, "other disable bits allow EHCI to start");
    CHECK_EQ(recordWrites, writes + 1, "successful start with no old record leaves none");

    disableTypes = 0;
    amd756 = 1;
    CoreAdd(&ext);
    CHECK_EQ(descriptorReads, 2, "PCI header selects the AMD-756 retry mask");
    CHECK_EQ(startCalls, starts + 2, "AMD-756 starts after the clean read");
    amd756 = 0;

    translated.List[0].PartialResourceList.PartialDescriptors[0] =
        raw.List.List[0].PartialResourceList.PartialDescriptors[0];
    ownedSlot = 1;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        int leaves = coreLeaves;
        unsigned oldUnmaps = unmapCalls;
        int oldDestroys = destroys;

        memset(&ext, 0, sizeof(ext));
        failAt = cases[i].failure;
        writes = recordWrites;
        CHECK_EQ((ULONG)FdoStart(&ext, &irp), (ULONG)STATUS_DEVICE_CONFIGURATION_ERROR,
                 "CoreAdd failure completes START with Code 10");
        CHECK(recordWrites == writes + 1 && tr_sfr_parse(recordData, recordBytes, &rec) &&
              rec.Step == cases[i].step && rec.Status == cases[i].status &&
              rec.Detail == cases[i].detail && rec.Attempt == 1,
              "failed START keeps the original CoreAdd record");
        CHECK(!ext.Host && !ext.Started && !ext.TakeOverPending && !ext.Slot &&
              !ext.Gate.Open && !ext.RootHub && !coreHeld && coreLeaves == leaves + 1 &&
              Fdos[0] == NULL && !rootHubs && ownedLeaves == ownedSweeps,
              "failed START withdraws its owned row and leaves no hub");
        if (failAt == START_CONTROLLER) {
            CHECK(destroys == oldDestroys + 1 && unmapCalls == oldUnmaps + 1,
                  "failed core start destroys the core and unmaps once");
        }
    }

    memset(Fdos, 0, sizeof(Fdos));
    memset(&ext, 0, sizeof(ext));
    failAt = START_CONNECT;
    irqSetting = 1;
    vmm = 1;
    VmmInitState = 1;
    CHECK_EQ((ULONG)FdoStart(&ext, &irp), (ULONG)STATUS_DEVICE_CONFIGURATION_ERROR,
             "required interrupt connection fails START");
    CHECK(tr_sfr_parse(recordData, recordBytes, &rec) && rec.Step == RDCU_SFR_STEP_CONNECT &&
          rec.Detail == (ULONG)STATUS_UNSUCCESSFUL, "the connection status reaches the Tree");
    CHECK(ext.Gate.Open && !ext.IfaceOn && !ext.Started && !ext.RootHub,
          "synchronous VMM failure keeps the log door open");
    irqSetting = 0;

    memset(Fdos, 0, sizeof(Fdos));
    memset(&ext, 0, sizeof(ext));
    ext.Pdo = &ext;
    VmmInitState = 0;
    failAt = START_CONTROLLER;
    writes = recordWrites;
    starts = startCalls;
    CHECK_EQ(FdoStart(&ext, &irp), STATUS_SUCCESS, "VMM defers take-over after completing START");
    CHECK(ext.TakeOverPending == 1 && ext.Gate.Open && startCalls == starts && recordWrites == writes,
          "pending take-over has no controller or failure record");
    VmmInitState = 1;
    CHECK(CoreEnter(CoreRequest), "deferred work owns the core gate");
    TakeOverStarts();
    TakeOverStarts();
    CoreLeave();
    CHECK(ext.PowerFailed && stateChanges == 1 && relationChanges == 0 && rootHubs == 0 &&
          !ext.RootHub && !ext.Host && ext.Gate.Open, "deferred failure reports once without a hub");
    CHECK(recordWrites == writes + 1 && tr_sfr_parse(recordData, recordBytes, &rec) &&
          rec.Step == RDCU_SFR_STEP_CONTROLLER && rec.Detail == (ULONG)-3,
          "deferred failure keeps the core start record");

    memset(Fdos, 0, sizeof(Fdos));
    memset(&ext, 0, sizeof(ext));
    vmm = 0;
    disableTypes = 4;
    failAt = START_OK;
    starts = startCalls;
    CHECK_EQ(FdoStart(&ext, &irp), STATUS_SUCCESS, "disabled controller completes START successfully");
    CHECK(ext.Started && !ext.Host && startCalls == starts && tr_sfr_parse(recordData, recordBytes, &rec) &&
          !tr_sfr_failed(&rec), "disabled controller stays untouched and clears the failure record");
}

static void test_sfr_layout(void)
{
    RDCU_SFR_IN in;
    TR_SFR x;

    /* The layout's words at their offsets, and the text after them. */
    CHECK_EQ(RDCU_SFR_O_TEXT, 64, "text at 64");
    CHECK_EQ(RDCU_SFR_O_TEXT + RDCU_SFR_TEXT_BYTES, RDCU_SFR_V1_BYTES,
             "the version 1 prefix ends with its text");
    CHECK_EQ(RDCU_SFR_O_ATTEMPT + 4, RDCU_SFR_O_TEXT, "words then text");
    sfr_in(&in, RDCU_SFR_DRV_XHCI, RDCU_SFR_STEP_HANDOFF);
    in.Detail = 7;
    in.Detail2 = 3;
    in.BarLow = 0xF7F00000UL;
    in.BarHigh = 0x1UL;
    in.BarLength = 0x10000UL;
    in.IntLevel = 11;
    in.IntVector = 0x93;
    in.Flags = RDCU_SFR_F_MEMORY | RDCU_SFR_F_INTERRUPT;
    in.Attempt = 2;
    memset(sfr, 0xEE, sizeof(sfr));
    RdcuSfrBuild(sfr, &in);
    CHECK_EQ(RDCU_SFR_GET32(sfr, 0), 0x52465352UL, "magic RSFR");
    CHECK(sfr[0] == 'R' && sfr[1] == 'S' && sfr[2] == 'F' && sfr[3] == 'R',
          "magic reads RSFR in a registry editor");
    CHECK_EQ(RDCU_SFR_GET32(sfr, 4), 2, "version 2");
    CHECK_EQ(RDCU_SFR_GET32(sfr, 8), 300, "300 bytes");
    CHECK_EQ(RDCU_SFR_GET32(sfr, 20), RDCU_SFR_STEP_HANDOFF, "step at 20");
    CHECK_EQ(RDCU_SFR_GET32(sfr, 24), 0xC000009AUL, "status at 24");
    CHECK_EQ(RDCU_SFR_GET32(sfr, 36), 0xF7F00000UL, "BAR at 36");
    CHECK(strcmp((const char *)sfr + 64, "BIOS hand-off") == 0,
          "the step's name as text");
    CHECK(sfr[95] == 0, "the text NUL-padded to the end");
    CHECK(sfr[300] == 0xEE, "nothing written past the record");
    CHECK(tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x) == 1, "read back");
    CHECK_EQ(x.Driver, RDCU_SFR_DRV_XHCI, "driver");
    CHECK_EQ(x.DriverVer, 0x00010800UL, "version");
    CHECK_EQ(x.Step, RDCU_SFR_STEP_HANDOFF, "step");
    CHECK_EQ(x.Status, 0xC000009AUL, "status");
    CHECK_EQ(x.Detail, 7, "detail");
    CHECK_EQ(x.Detail2, 3, "detail 2");
    CHECK_EQ(x.BarLow, 0xF7F00000UL, "bar low");
    CHECK_EQ(x.BarHigh, 1, "bar high");
    CHECK_EQ(x.BarLength, 0x10000UL, "bar length");
    CHECK_EQ(x.IntLevel, 11, "level");
    CHECK_EQ(x.IntVector, 0x93, "vector");
    CHECK_EQ(x.Attempt, 2, "attempt");
    CHECK(strcmp(x.Text, "BIOS hand-off") == 0, "text");
    CHECK(tr_sfr_failed(&x), "failed");
    sfr_render(&x);
    CHECK(strstr(text, "Start failure: the BIOS did not hand the controller "
                       "over.") != NULL, "the step's words");
    CHECK(strstr(text, "Status:        0xC000009A") != NULL, "the status");
    CHECK(strstr(text, "initialisation step 7, code 3") != NULL,
          "the core's step and code");
    CHECK(strstr(text, "memory at 00000001F7F00000h, 65536 bytes") != NULL,
          "the window above 4 GB whole");
    CHECK(strstr(text, "Interrupt:     line, level 11, vector 147") != NULL,
          "the line");
    CHECK(strstr(text, "Driver:        rdcuxhci 0.1.8.0") != NULL &&
              strstr(text, "test build") == NULL,
          "the driver and version, a release build");
    CHECK(strstr(text, "Failed starts: 2 in a row") != NULL, "two in a row");
}

static void test_sfr_steps(void)
{
    static const char * const words[] = {
        "Windows' bus driver refused to start the controller",
        "the driver refused the start before it used the controller",
        "Windows gave the controller no resources",
        "Windows gave the controller no register window the driver can use",
        "Windows gave the controller no interrupt the driver can use",
        "the interrupt delivery the settings ask for was refused",
        "the controller's registers could not be mapped",
        "no DMA memory could be had for the controller",
        "the controller's interrupt could not be connected",
        "the BIOS did not hand the controller over",
        "the controller did not halt or reset",
        "the controller's capabilities or version were refused",
        "the controller's initialisation failed",
        "another step of the start failed",
        "the registers at the address Windows gave are not the controller's"
    };
    static const struct {
        unsigned long Code;
        const char *Line;
    } other[] = {
        {RDCU_SFR_AT_THREAD, "  Detail:        the controller's thread was not started\r\n"},
        {RDCU_SFR_AT_NOOP, "  Detail:        interrupt mode 4's first interrupt did not come\r\n"},
        {RDCU_SFR_AT_SLOTS, "  Detail:        more controllers than the driver serves\r\n"},
        {RDCU_SFR_AT_BUSY, "  Detail:        the driver was busy and the start timed out\r\n"},
        {RDCU_SFR_AT_PCI, "  Detail:        the controller's PCI function was not found\r\n"},
        {RDCU_SFR_AT_STATE, "  Detail:        no memory for the controller's state\r\n"},
        {RDCU_SFR_AT_TEST, "  Detail:        the test build's RdcUsbQemuStartFailLate\r\n"}
    };
    RDCU_SFR_IN in;
    TR_SFR x;
    unsigned long st;
    size_t i;

    /* The Tree and the builder each name every step. */
    CHECK_EQ(sizeof(words) / sizeof(words[0]), RDCU_SFR_STEP_LAST,
             "expected words for every step");
    for (st = 1; st <= sizeof(words) / sizeof(words[0]); st++) {
        const char *actual = tr_sfr_step_words(st);

        CHECK(actual != NULL && strcmp(actual, words[st - 1]) == 0,
              words[st - 1]);
        sfr_in(&in, RDCU_SFR_DRV_XHCI, st);
        RdcuSfrBuild(sfr, &in);
        CHECK((tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x) == 1 &&
               strcmp(x.Text, "other") != 0) ||
                  st == RDCU_SFR_STEP_OTHER,
              "each step its own name");
    }
    CHECK(tr_sfr_step_words(0) == NULL, "cleared has no failure words");
    CHECK(tr_sfr_step_words(RDCU_SFR_STEP_LAST + 1) == NULL,
          "a later step is not known");
    /* A later driver's step: its own text shown. */
    sfr_in(&in, RDCU_SFR_DRV_XHCI, RDCU_SFR_STEP_LAST + 1);
    RdcuSfrBuild(sfr, &in);
    memcpy(sfr + RDCU_SFR_O_TEXT, "new step\0", 9);
    tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x);
    CHECK(strstr(sfr_render(&x), "Start failure: new step.") != NULL,
          "an unknown step by its text");
    /* The core's InitStep told as steps. */
    CHECK_EQ(RDCU_SFR_STEP_OF_INIT(7), RDCU_SFR_STEP_HANDOFF, "7 hand-off");
    CHECK_EQ(RDCU_SFR_STEP_OF_INIT(8), RDCU_SFR_STEP_HALT_RESET, "8 halt");
    CHECK_EQ(RDCU_SFR_STEP_OF_INIT(9), RDCU_SFR_STEP_HALT_RESET, "9 reset");
    CHECK_EQ(RDCU_SFR_STEP_OF_INIT(4), RDCU_SFR_STEP_CAPS, "4 caps");
    CHECK_EQ(RDCU_SFR_STEP_OF_INIT(5), RDCU_SFR_STEP_CAPS, "5 caps");
    CHECK_EQ(RDCU_SFR_STEP_OF_INIT(0), RDCU_SFR_STEP_CONTROLLER, "0 none");
    CHECK_EQ(RDCU_SFR_STEP_OF_INIT(16), RDCU_SFR_STEP_CONTROLLER, "16 ring");
    CHECK_EQ(RDCU_SFR_STEP_OF_INIT(250), RDCU_SFR_STEP_CONTROLLER,
             "250 the fail-inject build");
    sfr_in(&in, RDCU_SFR_DRV_XHCI, RDCU_SFR_STEP_LOWER);
    in.Flags = 0;
    RdcuSfrBuild(sfr, &in);
    CHECK(tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x) == 1, "parse lower refusal");
    sfr_render(&x);
    CHECK(strstr(text, "Registers:") == NULL && strstr(text, "Interrupt:") == NULL,
          "no resources for a lower refusal");
    /* No resources: the window and the interrupt said as none given. */
    sfr_in(&in, RDCU_SFR_DRV_XHCI, RDCU_SFR_STEP_RES_NO_INT);
    in.Flags = RDCU_SFR_F_MEMORY;
    in.BarLow = 0xFE000000UL;
    in.BarLength = 0x2000;
    RdcuSfrBuild(sfr, &in);
    tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x);
    sfr_render(&x);
    CHECK(strstr(text, "no interrupt the driver can use") != NULL, "no int");
    CHECK(strstr(text, "Interrupt:     none given") != NULL, "none given");
    CHECK(strstr(text, "memory at 00000000FE000000h, 8192 bytes") != NULL,
          "the window it had");
    sfr_in(&in, RDCU_SFR_DRV_XHCI, RDCU_SFR_STEP_RES_NONE);
    RdcuSfrBuild(sfr, &in);
    tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x);
    sfr_render(&x);
    CHECK(strstr(text, "Registers:     none given") != NULL, "no window");
    CHECK(strstr(text, "Interrupt:") == NULL, "no interrupt line for none");
    /* A refusal before the resources says neither. */
    sfr_in(&in, RDCU_SFR_DRV_XHCI, RDCU_SFR_STEP_REFUSED);
    in.Detail = 0xFFFFFFFFUL;
    RdcuSfrBuild(sfr, &in);
    tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x);
    sfr_render(&x);
    CHECK(strstr(text, "the controller was already started, "
                       "or its map pump was quarantined") != NULL,
          "both reasons for the same refusal detail");
    CHECK(strstr(text, "Registers:") == NULL && strstr(text, "Interrupt:") == NULL,
          "no resources for a refusal");
    sfr_in(&in, RDCU_SFR_DRV_XHCI, RDCU_SFR_STEP_OTHER);
    for (i = 0; i < sizeof(other) / sizeof(other[0]); i++) {
        in.Detail = other[i].Code;
        RdcuSfrBuild(sfr, &in);
        CHECK(tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x) == 1, "parse other step");
        CHECK(strstr(sfr_render(&x), other[i].Line) != NULL, other[i].Line);
    }
    in.Detail = 0xFFFFFFFFUL;
    RdcuSfrBuild(sfr, &in);
    CHECK(tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x) == 1, "parse unknown detail");
    sfr_render(&x);
    CHECK(strstr(text, "Start failure: another step of the start failed.") != NULL &&
          strstr(text, "Detail:") == NULL, "unknown detail has no line");
    in.Detail = RDCU_SFR_AT_TEST;
    in.Flags = RDCU_SFR_F_TEST | RDCU_SFR_F_MEMORY | RDCU_SFR_F_INTERRUPT |
               RDCU_SFR_F_MESSAGE;
    RdcuSfrBuild(sfr, &in);
    tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x);
    sfr_render(&x);
    CHECK(strstr(text, "RdcUsbQemuStartFailLate") != NULL, "the test refusal");
    CHECK(strstr(text, "(test build)") != NULL, "a test build");
    CHECK(strstr(text, "message-signalled") != NULL, "a message");
    CHECK(strstr(text, "Failed starts") == NULL, "a first failure not counted");
    /* rdcuehci: a port window, its own codes, no interrupt line. */
    sfr_in(&in, RDCU_SFR_DRV_EHCI, RDCU_SFR_STEP_CONTROLLER);
    in.Detail = (unsigned long)-5;
    in.Flags = RDCU_SFR_F_MEMORY | RDCU_SFR_F_PORTS;
    in.BarLow = 0xE000;
    in.BarLength = 32;
    RdcuSfrBuild(sfr, &in);
    tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x);
    sfr_render(&x);
    CHECK(strstr(text, "code -5") != NULL, "the driver's answer, signed");
    CHECK(strstr(text, "I/O ports at E000h, 32 bytes") != NULL, "ports");
    CHECK(strstr(text, "Interrupt:") == NULL, "rdcuehci polls");
    CHECK(strstr(text, "rdcuehci 0.1.8.0") != NULL, "rdcuehci named");
    in.BarHigh = 1;
    RdcuSfrBuild(sfr, &in);
    tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x);
    CHECK(strstr(sfr_render(&x), "I/O ports at 000000010000E000h") != NULL,
          "a port above 32 bits whole");
    /* rdcuehci's window refused: the window as given, the check in
     * words, a check this tool does not know by its number. */
    sfr_in(&in, RDCU_SFR_DRV_EHCI, RDCU_SFR_STEP_RES_NO_MEMORY);
    in.Detail = RDCU_SFR_EHCI_PICK_HIGH;
    in.Flags = RDCU_SFR_F_MEMORY;
    in.BarLow = 0x00000000UL;
    in.BarHigh = 0x2UL;
    in.BarLength = 0x400;
    RdcuSfrBuild(sfr, &in);
    tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x);
    sfr_render(&x);
    CHECK(strstr(text, "the memory window is at 0 or above 4 GB") != NULL,
          "the pick in words");
    CHECK(strstr(text, "memory at 0000000200000000h, 1024 bytes") != NULL,
          "the refused window shown");
    in.Detail = RDCU_SFR_EHCI_PICK_PORT_XLATE;
    RdcuSfrBuild(sfr, &in);
    tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x);
    CHECK(strstr(sfr_render(&x), "not translated to themselves") != NULL,
          "the translation check");
    in.Detail = RDCU_SFR_EHCI_PICK_PORT_RANGE;
    RdcuSfrBuild(sfr, &in);
    tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x);
    CHECK(strstr(sfr_render(&x), "outside 1 to FFFFh") != NULL,
          "the range check");
    in.Detail = 9;
    RdcuSfrBuild(sfr, &in);
    tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x);
    CHECK(strstr(sfr_render(&x), "window check 9") != NULL,
          "an unknown check by number");
    /* A message grant: its count, never read as a line's level. */
    sfr_in(&in, RDCU_SFR_DRV_XHCI, RDCU_SFR_STEP_CONTROLLER);
    in.Flags = RDCU_SFR_F_INTERRUPT | RDCU_SFR_F_MESSAGE;
    in.IntLevel = 8;
    in.IntVector = 0xB1;
    RdcuSfrBuild(sfr, &in);
    tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x);
    sfr_render(&x);
    CHECK(strstr(text, "message-signalled, 8 messages, vector 177") != NULL,
          "the messages");
    CHECK(strstr(text, "level") == NULL, "no level for a message");
    in.IntLevel = 1;
    RdcuSfrBuild(sfr, &in);
    tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x);
    CHECK(strstr(sfr_render(&x), "1 message, vector") != NULL, "one message");
}

static void test_sfr_refusals(void)
{
    RDCU_SFR_IN in;
    TR_SFR x;

    sfr_in(&in, RDCU_SFR_DRV_XHCI, RDCU_SFR_STEP_DMA);
    RdcuSfrBuild(sfr, &in);
    CHECK(tr_sfr_parse(sfr, RDCU_SFR_BYTES - 1, &x) == 0, "one byte short");
    CHECK(tr_sfr_parse(NULL, RDCU_SFR_BYTES, &x) == 0, "no data");
    CHECK(tr_sfr_parse(sfr, RDCU_SFR_BYTES + 16, &x) == 1, "a longer value");
    sfr[0] ^= 1;
    CHECK(tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x) == 0, "another magic");
    sfr[0] ^= 1;
    RDCU_SFR_PUT32(sfr, RDCU_SFR_O_VERSION, 0UL);
    CHECK(tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x) == 0, "version 0");
    RDCU_SFR_PUT32(sfr, RDCU_SFR_O_VERSION, 3UL);
    CHECK(tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x) == 1 && x.Step == RDCU_SFR_STEP_DMA,
          "a later version read by version 1's fields");
    RDCU_SFR_PUT32(sfr, RDCU_SFR_O_BYTES, 95UL);
    CHECK(tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x) == 0, "a length below 96");
    RDCU_SFR_PUT32(sfr, RDCU_SFR_O_BYTES, 100UL);
    CHECK(tr_sfr_parse(sfr, 99, &x) == 0,
          "a length past the value");
    CHECK(tr_sfr_parse(sfr, 100, &x) == 1, "a longer record whole");
    RDCU_SFR_PUT32(sfr, RDCU_SFR_O_BYTES, 96UL);
    /* A text with no NUL and a byte not printable. */
    memset(sfr + RDCU_SFR_O_TEXT, 'A', RDCU_SFR_TEXT_BYTES);
    sfr[RDCU_SFR_O_TEXT + 1] = 0x07;
    CHECK(tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x) == 1 &&
              strlen(x.Text) == RDCU_SFR_TEXT_BYTES && x.Text[1] == '?',
          "the text bounded and made printable");
}

/* The 0.1.8.0 reader's fixed offsets and length rules. */
static int sfr_v1_fields(const unsigned char *b, size_t n)
{
    return n >= 96 && RDCU_SFR_GET32(b, 0) == 0x52465352UL &&
           RDCU_SFR_GET32(b, 4) != 0 && RDCU_SFR_GET32(b, 8) >= 96 &&
           RDCU_SFR_GET32(b, 8) <= n &&
           RDCU_SFR_GET32(b, 12) == 1 && RDCU_SFR_GET32(b, 16) == 0x00010800UL &&
           RDCU_SFR_GET32(b, 20) == 13 && RDCU_SFR_GET32(b, 24) == 0xC000009AUL &&
           RDCU_SFR_GET32(b, 28) == 6 && RDCU_SFR_GET32(b, 32) == 5 &&
           RDCU_SFR_GET32(b, 60) == 1 &&
           strcmp((const char *)b + 64, "controller initialisation") == 0;
}

static void test_sfr_port_map_build(void)
{
    RDCU_SFR_IN in;
    TR_SFR x;
    unsigned long i;

    sfr_in(&in, RDCU_SFR_DRV_XHCI, RDCU_SFR_STEP_CONTROLLER);
    in.Detail = 6;
    in.Detail2 = 5;
    in.Flags = RDCU_SFR_F_PORTMAP | RDCU_SFR_F_INIT;
    in.InitStep = 6;
    in.InitValid = 0x1FFF;
    in.WaitedUs = 1200;
    for (i = 0; i < 8; i++) {
        in.InitIdentity[i] = i + 1;
    }
    for (i = 0; i < 4; i++) {
        in.InitWord[i] = i + 10;
    }
    in.UsbCapabilityCount = 16;
    for (i = 0; i < 16; i++) {
        in.UsbCapabilityEvidence[i] = RDCU_SFR_MAP_PACK(3, 0x10, i + 1, 1);
        in.UsbCapabilityDetail[i] = RDCU_SFR_MAP_DETAIL_PACK(1, 2, RDCU_SFR_MAP_DETAIL_KEPT);
    }
    RdcuSfrBuild(sfr, &in);
    CHECK(RDCU_SFR_BYTES <= 512 && RDCU_SFR_GET32(sfr, 8) == 300,
          "largest record fits in 512 bytes");
    CHECK(RDCU_SFR_GET32(sfr, 96) == 1 && RDCU_SFR_GET32(sfr, 124) == 8 &&
          RDCU_SFR_GET32(sfr, 128) == 10 && RDCU_SFR_GET32(sfr, 140) == 13 &&
          RDCU_SFR_GET32(sfr, 144) == 1200 && RDCU_SFR_GET32(sfr, 148) == 0x1FFF &&
          RDCU_SFR_GET32(sfr, 152) == 6, "snapshot offsets");
    CHECK(sfr_v1_fields(sfr, 300), "0.1.8.0 reads the version 1 fields of version 2");
    CHECK(RDCU_SFR_GET32(sfr, 56) == 0x30 && RDCU_SFR_GET32(sfr, 156) == 16 &&
          RDCU_SFR_GET32(sfr, 160) == 16 && RDCU_SFR_GET32(sfr, 164) == 0,
          "version 2 tail words at 156, 160 and 164");
    CHECK(RDCU_SFR_GET32(sfr, 172) == 0x03100101UL &&
          RDCU_SFR_GET32(sfr, 292) == 0x03101001UL &&
          RDCU_SFR_GET32(sfr, 296) == 0x221UL, "entries at 172 through 299");
    CHECK(tr_sfr_parse(sfr, 300, &x) && x.HavePortMap &&
          x.StoredCapabilityCount == 16 && x.UsbCapabilityCount == 16 &&
          !x.SkippedProtocolCount, "read the full tail");
    for (i = 0; i < 16; i++) {
        CHECK_EQ(x.UsbCapabilityEvidence[i], in.UsbCapabilityEvidence[i], "packed entry");
        CHECK_EQ(x.UsbCapabilityDetail[i], in.UsbCapabilityDetail[i], "packed detail");
    }

    in.UsbCapabilityCount = 19;
    in.SkippedProtocolCount = 3;
    in.TrimmedProtocolCount = 2;
    RdcuSfrBuild(sfr, &in);
    CHECK(tr_sfr_parse(sfr, 300, &x) && x.HavePortMap &&
          x.StoredCapabilityCount == 16 && x.UsbCapabilityCount == 19 &&
          x.SkippedProtocolCount == 3 && x.TrimmedProtocolCount == 2, "oversized list keeps first sixteen entries");
    CHECK(strstr(sfr_render(&x), "USB 3.1 port 16 (kept); and 3 more not stored; 3 skipped; 2 trimmed")
          != NULL, "omitted evidence and skipped groups are reported");
    RDCU_SFR_PUT32(sfr, 160, 17);
    CHECK(tr_sfr_parse(sfr, 300, &x) && !x.HavePortMap, "invalid entry count ignored");

    in.Flags = 0;
    RdcuSfrBuild(sfr, &in);
    CHECK(RDCU_SFR_GET32(sfr, 96) == 0 && RDCU_SFR_GET32(sfr, 168) == 0,
          "flag clear leaves no tail evidence");
    CHECK(tr_sfr_parse(sfr, 300, &x) && !x.HavePortMap, "unflagged tail ignored");
}

static void test_sfr_port_map_text(void)
{
    TR_SFR x;
    static const unsigned long amd[] = {
        0x02000104UL, 0x03100501UL, 0x03100601UL, 0x03100701UL, 0x03100801UL
    };
    unsigned long i;

    memset(sfr, 0, sizeof(sfr));
    RDCU_SFR_PUT32(sfr, 0, 0x52465352UL);
    RDCU_SFR_PUT32(sfr, 4, 2);
    RDCU_SFR_PUT32(sfr, 8, 300);
    RDCU_SFR_PUT32(sfr, 12, 1);
    RDCU_SFR_PUT32(sfr, 20, 13);
    RDCU_SFR_PUT32(sfr, 28, 6);
    RDCU_SFR_PUT32(sfr, 32, 5);
    RDCU_SFR_PUT32(sfr, 56, 0x10);
    RDCU_SFR_PUT32(sfr, 156, 5);
    RDCU_SFR_PUT32(sfr, 160, 5);
    for (i = 0; i < 5; i++) {
        RDCU_SFR_PUT32(sfr, 172 + 8 * i, amd[i]);
        RDCU_SFR_PUT32(sfr, 176 + 8 * i, 0x200);
    }
    CHECK(tr_sfr_parse(sfr, 300, &x), "read the AMD port map");
    CHECK(strstr(sfr_render(&x),
                 "  Detail:        the port map (initialisation step 6), "
                 "more port groups than drivers before 0.1.9.0 accepted "
                 "(code 5)\r\n"
                 "  Port map:      5 USB protocol capabilities: USB 2.0 ports 1-4 (kept); "
                 "USB 3.1 port 5 (kept); USB 3.1 port 6 (kept); "
                 "USB 3.1 port 7 (kept); USB 3.1 port 8 (kept)\r\n")
          != NULL, "AMD port-map explanation and capability layout");
    CHECK(!tr_sfr_parse(sfr, 299, &x), "a truncated value is refused");
    RDCU_SFR_PUT32(sfr, 8, 299);
    CHECK(tr_sfr_parse(sfr, 300, &x) &&
          strstr(sfr_render(&x), "Port map:") == NULL,
          "the length word must cover the tail");
    RDCU_SFR_PUT32(sfr, 4, 1);
    RDCU_SFR_PUT32(sfr, 8, 96);
    RDCU_SFR_PUT32(sfr, 56, 0);
    CHECK(tr_sfr_parse(sfr, 96, &x) && x.Detail == 6 && x.Detail2 == 5 &&
          strstr(sfr_render(&x), "Port map:") == NULL, "version 1 still reads");
}

static void test_sfr_v2_wire(void)
{
    TR_SFR x;
    unsigned char record[300];
    unsigned long version;

    memset(record, 0, sizeof(record));
    RDCU_SFR_PUT32(record, 0, 0x52465352UL);
    RDCU_SFR_PUT32(record, 8, sizeof(record));
    RDCU_SFR_PUT32(record, 12, 1);
    RDCU_SFR_PUT32(record, 20, 10);
    RDCU_SFR_PUT32(record, 28, 7);
    RDCU_SFR_PUT32(record, 56, 0x30);
    RDCU_SFR_PUT32(record, 96, 0x01100040UL);
    RDCU_SFR_PUT32(record, 128, 0x00010000UL);
    RDCU_SFR_PUT32(record, 144, 1234);
    RDCU_SFR_PUT32(record, 148, 0x1101);
    RDCU_SFR_PUT32(record, 152, 7);
    RDCU_SFR_PUT32(record, 156, 1);
    RDCU_SFR_PUT32(record, 160, 1);
    RDCU_SFR_PUT32(record, 172, 0x02000104UL);
    RDCU_SFR_PUT32(record, 176, 0x0200);
    for (version = 2; version <= 3; version++) {
        const char *text;

        RDCU_SFR_PUT32(record, 4, version);
        CHECK(tr_sfr_parse(record, sizeof(record), &x) && x.Version == version,
              "read the wire fixture at version 2 or 3");
        text = sfr_render(&x);
        CHECK(strstr(text, "CAPLENGTH/HCIVERSION 0x01100040") != NULL, "identity DWORD");
        CHECK(strstr(text, "USBLEGSUP before 0x00010000") != NULL, "handoff DWORD");
        CHECK(strstr(text, "1.234 ms") != NULL, "accounted wait");
        CHECK(strstr(text, "USB 2.0 ports 1-4 (kept)") != NULL, "paired evidence words");
    }
}

static void test_sfr_port_outcomes(void)
{
    static const char * const outcomes[] = {
        "kept", "kept, range cut to the controller's ports", "kept trimmed",
        "kept, speed list or slot type not fully read",
        "skipped (more than sixteen)", "skipped (no ports or unsupported revision)",
        "skipped (wholly overlapped or out of range)", "refused"
    };
    RDCU_SFR_IN in;
    TR_SFR x;
    unsigned long i;
    char expected[100];

    sfr_in(&in, RDCU_SFR_DRV_XHCI, RDCU_SFR_STEP_CONTROLLER);
    in.Flags = RDCU_SFR_F_PORTMAP;
    in.UsbCapabilityCount = 8;
    for (i = 0; i < in.UsbCapabilityCount; i++) {
        in.UsbCapabilityEvidence[i] = RDCU_SFR_MAP_PACK(3, 0x10, i + 5, 1);
        in.UsbCapabilityDetail[i] = RDCU_SFR_MAP_DETAIL_PACK(3, 1, i + 1);
    }
    RdcuSfrBuild(sfr, &in);
    CHECK(tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x), "read the outcome fixture");
    for (i = 0; i < in.UsbCapabilityCount; i++) {
        sprintf(expected, "USB 3.1 port %lu (%s)", i + 5, outcomes[i]);
        CHECK(strstr(sfr_render(&x), expected) != NULL, expected);
    }
}

static void test_sfr_init_steps(void)
{
    static const struct {
        unsigned long step;
        unsigned long valid;
        unsigned long word[4];
        const char *name;
        const char *text[4];
    } cases[] = {
        {7, 0xF00, {0x10000, 0x1000000, 0x8001, 0x8000}, "7 (BIOS hand-off)",
         {"BIOS owned 1, OS owned 0", "BIOS owned 0, OS owned 1",
          "SMI enables 0x8001, SMI status 0x0", "USBLEGCTLSTS after 0x00008000"}},
        {7, 0xF00, {0x10000, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL}, "7 (BIOS hand-off)",
         {"BIOS owned 1, OS owned 0", "USBLEGSUP after 0xFFFFFFFF (the controller did not answer)", "USBLEGCTLSTS before 0xFFFFFFFF (the controller did not answer)",
          "USBLEGCTLSTS after 0xFFFFFFFF (the controller did not answer)"}},
        {8, 0x700, {0xFFFFFFFFUL, 0xFFFFFFFFUL, 1}, "8 (halt)",
         {"USBCMD 0xFFFFFFFF (the controller did not answer)", "USBSTS 0xFFFFFFFF (the controller did not answer)", NULL}},
        {8, 0x700, {0, 4, 1}, "8 (halt)",
         {"Run 0, HCRST 0", "HCHalted 0, CNR 0, HSE 1", "HCHalted set"}},
        {9, 0x700, {2, 0x801, 3}, "9 (reset)",
         {"Run 0, HCRST 1", "HCHalted 1, CNR 1, HSE 0", "HCRST clear"}},
        {18, 0x700, {1, 1, 2}, "18 (run)",
         {"Run 1, HCRST 0", "HCHalted 1, CNR 0, HSE 0", "HCHalted clear"}},
        {12, 0x300, {5, 3}, "12 (page size)",
         {"PAGESIZE 0x00000005 (4 KB, 16 KB)", "Scratchpads 0x00000003 (3)"}},
        {13, 0xC00, {0, 0, 0xF, 4096}, "13 (DMA layout)",
         {NULL, NULL, "DMA flags 0x0000000F (AC64 1, scratchpads above 4 GB 1, "
                       "common buffer or DCBAA above 4 GB 1, size refused 1)",
          "Common buffer 0x00001000 (4096 bytes)"}},
        {14, 0x700, {1, 2, 4}, "14 (DCBAA)",
         {"PAGESIZE 0x00000001 (4 KB)", "Scratchpads 0x00000002",
          "common buffer or DCBAA above 4 GB 1"}},
        {2, 0x200, {0, 1}, "2 (interrupt)", {NULL, "Interrupt Pin 0x00000001 (A)"}},
        {3, 0x300, {6, 2}, "3 (bus master)",
         {"memory 1, bus master 1, INTx disable 0", "Interrupt Pin 0x00000002 (B)"}},
        {17, 0x300, {0x402, 4}, "17 (bus master restore)",
         {"memory 1, bus master 0, INTx disable 1", "Interrupt Pin 0x00000004 (D)"}},
        {21, 0xF00, {3, 0xFFFFFFFFUL, 0x80000012UL, 0x15}, "21 (No Op)",
         {"No Op submit status 0x00000003", NULL, "Command enqueue 0x80000012 (index 18, cycle 1)",
          "Event dequeue 0x00000015 (index 21, cycle 0)"}},
        {6, 0xF00, {3, 4, 5, 6}, "6 (port map)",
         {"Parser status 0x00000003", "Retained groups 0x00000004",
          "Skipped groups 0x00000005", "Trimmed groups 0x00000006"}},
        {11, 0xF00, {11, 4, 5, 6}, "11 (port map recheck)",
         {"Parser status 0x0000000B", "Retained groups 0x00000004",
          "Skipped groups 0x00000005", "Trimmed groups 0x00000006"}},
        {10, 0, {0}, "10 (capability recheck)", {NULL}}
    };
    static const unsigned long identity[8] = {
        0x01100040, 0x08000420, 0x18400000, 0x56780012,
        0x01000005, 0x14, 0x1001, 0x201F
    };
    RDCU_SFR_IN in;
    TR_SFR x;
    unsigned int c;
    unsigned int i;

    for (c = 0; c < sizeof(cases) / sizeof(cases[0]); c++) {
        const char *text;

        sfr_in(&in, RDCU_SFR_DRV_XHCI, RDCU_SFR_STEP_OF_INIT(cases[c].step));
        in.Detail = cases[c].step;
        in.Flags = RDCU_SFR_F_INIT;
        in.InitStep = cases[c].step;
        in.InitValid = cases[c].valid | 0x10F7;
        in.WaitedUs = 25;
        memcpy(in.InitIdentity, identity, sizeof(identity));
        memcpy(in.InitWord, cases[c].word, sizeof(in.InitWord));
        RdcuSfrBuild(sfr, &in);
        CHECK(tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x) && x.HaveInit, cases[c].name);
        CHECK_EQ(x.InitStep, in.InitStep, "init step");
        CHECK_EQ(x.InitValid, in.InitValid, "validity mask");
        CHECK_EQ(x.WaitedUs, in.WaitedUs, "waited microseconds");
        for (i = 0; i < 8; i++) {
            CHECK_EQ(x.InitIdentity[i], identity[i], "raw identity DWORD");
        }
        text = sfr_render(&x);
        CHECK(strstr(text, cases[c].name) != NULL, cases[c].name);
        if (cases[c].step == RDCU_SFR_INIT_NOOP) {
            CHECK(strstr(text, "USBSTS") == NULL && strstr(text, "0xFFFFFFFF") == NULL,
                  "reserved No Op word omitted even if marked valid");
        }
        CHECK(strstr(text, "xHCI 1.10") && strstr(text, "MaxSlots 32, MaxIntrs 4, MaxPorts 8") &&
              strstr(text, "scratchpads 67") && strstr(text, "AC64 1, CSZ 1, xECP 0x100") &&
              strstr(text, "HCCPARAMS2 0x00000014 (FSC 1, LEC 1)") && strstr(text, "DBOFF 0x00001001") &&
              strstr(text, "RTSOFF 0x0000201F") && strstr(text, "HCSPARAMS3") == NULL &&
              strstr(text, "Waits asked for in this step: 0.025 ms"), "decoded identity, validity and wait");
        for (i = 0; i < 4; i++) {
            CHECK_EQ(x.InitWord[i], cases[c].word[i], "step DWORD");
            if (cases[c].text[i] != NULL) {
                CHECK(strstr(text, cases[c].text[i]) != NULL, cases[c].text[i]);
            }
        }
    }
}

static void test_sfr_clear(void)
{
    RDCU_SFR_IN in;
    TR_SFR x;
    unsigned char odd[4] = {1, 2, 3, 4};

    /* The cleared record: written only over a value that is not already
     * this layout's cleared record (the caller asks only for a value that
     * is there). */
    sfr_in(&in, RDCU_SFR_DRV_XHCI, RDCU_SFR_STEP_NONE);
    in.Status = 0;
    RdcuSfrBuild(sfr, &in);
    CHECK(RdcuSfrNeedsClear(sfr, RDCU_SFR_BYTES, RDCU_SFR_BYTES, 1) == 0,
          "cleared needs none");
    CHECK(RdcuSfrNeedsClear(sfr, RDCU_SFR_O_STEP + 4, RDCU_SFR_BYTES + 16, 1) == 0,
          "a longer cleared value, read to its step, needs none");
    CHECK(strcmp((const char *)sfr + 64, "cleared") == 0, "its text");
    CHECK(tr_sfr_parse(sfr, RDCU_SFR_BYTES, &x) == 1 && !tr_sfr_failed(&x),
          "read as not failed");
    CHECK(strstr(sfr_render(&x), "none; the last start succeeded") != NULL,
          "said as succeeded");
    CHECK(RdcuSfrNeedsClear(sfr, RDCU_SFR_BYTES, RDCU_SFR_BYTES, 0) == 1,
          "the cleared bytes of another type are written over");
    CHECK(RdcuSfrNeedsClear(sfr, 24, 24, 1) == 1,
          "a short value with a cleared header is written over");
    CHECK(RdcuSfrNeedsClear(sfr, 0, 0, 1) == 1, "an empty value is written over");
    CHECK(RdcuSfrNeedsClear(odd, sizeof(odd), sizeof(odd), 1) == 1,
          "a short value is written over");
    sfr_in(&in, RDCU_SFR_DRV_XHCI, RDCU_SFR_STEP_MAP);
    RdcuSfrBuild(sfr, &in);
    CHECK(RdcuSfrNeedsClear(sfr, RDCU_SFR_O_STEP + 4, RDCU_SFR_BYTES, 1) == 1,
          "a failure is cleared, read to its step");
    sfr[0] = 0;
    CHECK(RdcuSfrNeedsClear(sfr, RDCU_SFR_BYTES, RDCU_SFR_BYTES, 1) == 1,
          "another magic is cleared");
    /* A cleared record of another version or a length word out of range
     * is written over with this layout's. */
    sfr_in(&in, RDCU_SFR_DRV_XHCI, RDCU_SFR_STEP_NONE);
    RdcuSfrBuild(sfr, &in);
    RDCU_SFR_PUT32(sfr, RDCU_SFR_O_VERSION, 3UL);
    CHECK(RdcuSfrNeedsClear(sfr, RDCU_SFR_BYTES, RDCU_SFR_BYTES, 1) == 1,
          "another version");
    RDCU_SFR_PUT32(sfr, RDCU_SFR_O_VERSION, 1UL);
    RDCU_SFR_PUT32(sfr, RDCU_SFR_O_BYTES, 96UL);
    CHECK(!RdcuSfrNeedsClear(sfr, 24, 96, 1), "a cleared version 1 stays");
    RDCU_SFR_PUT32(sfr, RDCU_SFR_O_BYTES, 64UL);
    CHECK(RdcuSfrNeedsClear(sfr, RDCU_SFR_BYTES, RDCU_SFR_BYTES, 1) == 1,
          "a short length word");
    RDCU_SFR_PUT32(sfr, RDCU_SFR_O_BYTES, 100UL);
    CHECK(RdcuSfrNeedsClear(sfr, 24, 96, 1) == 1,
          "a length word past the value");
}

/* Design record 0262, section 3, item 3: one controller node's state. */
static void test_down_controller_match(void)
{
    CHECK(tr_down_controller_match(4, "USB\\0001", 4, "USB\\0002"),
          "same node despite different driver keys");
    CHECK(tr_down_controller_match(-1, "USB\\0002", 4, "usb\\0002"),
          "same driver key ignoring case despite missing controller node");
    CHECK(!tr_down_controller_match(3, "USB\\0001", 4, "USB\\0002"),
          "different node and driver key");
    CHECK(!tr_down_controller_match(-1, "", 4, "USB\\0002"),
          "missing controller node and empty driver key");
}

static void test_col_log_tail(void)
{
    TR_U32 offset;
    TR_U32 offsetHigh;
    TR_U32 length;

    tr_col_log_tail(0UL, 0, &offset, &offsetHigh, &length);
    CHECK(offsetHigh == 0 && offset == 0 && length == 0, "empty log");
    tr_col_log_tail(262143UL, 0, &offset, &offsetHigh, &length);
    CHECK(offsetHigh == 0 && offset == 0 && length == 262143UL, "one byte below the limit");
    tr_col_log_tail(262144UL, 0, &offset, &offsetHigh, &length);
    CHECK(offsetHigh == 0 && offset == 0 && length == 262144UL, "exactly at the limit");
    tr_col_log_tail(262145UL, 0, &offset, &offsetHigh, &length);
    CHECK(offsetHigh == 0 && offset == 1 && length == 262144UL, "one byte above the limit");
    tr_col_log_tail(524293UL, 0, &offset, &offsetHigh, &length);
    CHECK(offsetHigh == 0 && offset == 262149UL && length == 262144UL, "only the last 256 KB");
    tr_col_log_tail(0, 1, &offset, &offsetHigh, &length);
    CHECK(offsetHigh == 0 && offset == 0xFFFC0000UL && length == COL_LOG_TAIL,
          "the tail of a 4 GB log");
    tr_col_log_tail(COL_LOG_TAIL, 1, &offset, &offsetHigh, &length);
    CHECK(offsetHigh == 1 && offset == 0 && length == COL_LOG_TAIL,
          "the tail starts at the 4 GB boundary");
}

static void test_col_log_read_ok(void)
{
    CHECK(tr_col_log_read_ok(1, 0, 0), "empty log");
    CHECK(tr_col_log_read_ok(1, COL_LOG_TAIL, COL_LOG_TAIL), "exact tail");
    CHECK(!tr_col_log_read_ok(1, COL_LOG_TAIL, COL_LOG_TAIL - 1),
          "the log shrank");
    CHECK(!tr_col_log_read_ok(0, 0, 0), "a failed read never succeeds");
    CHECK(!tr_col_log_read_ok(1, 9, 10), "the length must match exactly");
}

static void test_col_can_overwrite(void)
{
    CHECK(tr_col_can_overwrite(0, TR_COL_UNVERIFIED),
          "new destination needs no identity");
    CHECK(tr_col_can_overwrite(1, TR_COL_DISTINCT),
          "existing distinct destination");
    CHECK(!tr_col_can_overwrite(1, TR_COL_ALIAS),
          "existing Setup log is protected");
    CHECK(!tr_col_can_overwrite(0, TR_COL_ALIAS),
          "a path alias is refused regardless of existence");
    CHECK(!tr_col_can_overwrite(1, TR_COL_UNVERIFIED),
          "an existing destination requires verified identity");
}

static void test_col_shared_log(void)
{
    TR_LGX x;
    TR_TEXT t;
    char clipped[24];
    TR_U32 cuts[] = { RDCU_LGX_K_TEXT, RDCU_LGX_K_XHCI_NOTES };
    unsigned int i;
    int allOk = 1;
    int sharedAt = -1;
    int entrySharedAt;
    TR_U32 n = ehci_image(0, "a log line\n");

    CHECK_EQ(tr_lgx_parse(img, n, &x), 1, "readable shared body");
    tr_text_init(&t, text, sizeof(text));
    CHECK(tr_lgx_text(&t, &x, "rdcuehci", 1, NULL),
          "the full text counts as a written body");
    tr_text_init(&t, clipped, sizeof(clipped));
    CHECK(!tr_lgx_text(&t, &x, "rdcuehci", 1, NULL),
          "a clipped entry cannot supply the shared body");
    tr_text_init(&t, text, sizeof(text));
    CHECK(!tr_lgx_text(&t, &x, "rdcuehci", 0, "earlier entry"),
          "a reference does not write a second copy");
    CHECK(strstr(text, "shown under earlier entry.") != NULL,
          "the reference names the writer when it has a node");
    tr_text_init(&t, text, sizeof(text));
    CHECK(!tr_lgx_text(&t, &x, "rdcuehci", 0, NULL) &&
          strstr(text, "They are shown under an earlier controller.") != NULL,
          "the reference can point to a writer without a node");
    n = ehci_image(RDCU_LGX_S_BUSY, "");
    CHECK_EQ(tr_lgx_parse(img, n, &x), 1, "busy log reply reads");
    tr_text_init(&t, text, sizeof(text));
    CHECK(!tr_lgx_text(&t, &x, "rdcuehci", 1, NULL),
          "the busy reply cannot supply the shared body");

    for (i = 0; i < sizeof(cuts) / sizeof(cuts[0]); i++) {
        img_begin(2);
        img_section(RDCU_LGX_K_TEXT, 0, "whole line\n", 11);
        img_section(cuts[i], RDCU_LGX_S_CUT_BY_MAX, "cut line\n", 9);
        n = img_end();
        CHECK_EQ(tr_lgx_parse(img, n, &x), 1, "cut section reply reads");
        tr_text_init(&t, text, sizeof(text));
        CHECK(!tr_lgx_text(&t, &x, "rdcuehci", 1, NULL),
              "either rendered section kind can make the log incomplete");
        CHECK(strstr(text, "whole line") != NULL && strstr(text, "cut line") != NULL,
              "a section cut leaves all available lines visible");
    }

    n = ehci_image(0, "export cut\n");
    put32(img, RDCU_LGX_H_FLAGS * 4, RDCU_LGX_F_CUT_BY_MAX);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 1, "cut export reply reads");
    tr_text_init(&t, text, sizeof(text));
    entrySharedAt = tr_lgx_text(&t, &x, "rdcuehci", 1, NULL) ? 0 : sharedAt;
    CHECK(strstr(text, "export cut") != NULL, "the cut text remains visible");
    tr_col_entry_written(&allOk, &sharedAt, entrySharedAt, 1, 0);
    CHECK(allOk && sharedAt == -1, "the export cut cannot claim the shared body");
    CHECK_EQ(tr_col_shared_log(sharedAt >= 0, 1), TR_COL_LOG_BODY,
             "a later door can supply the shared body after an export cut");

    CHECK_EQ(tr_col_shared_log(0, 0), TR_COL_LOG_NONE,
             "a failed read cannot claim the shared log");
    CHECK_EQ(tr_col_shared_log(0, 1), TR_COL_LOG_BODY,
             "an entry can write the body after a failure or a skipped node");
    CHECK_EQ(tr_col_shared_log(1, 1), TR_COL_LOG_REFERENCE,
             "a later readable controller refers to the shared log");
    CHECK_EQ(tr_col_shared_log(1, 0), TR_COL_LOG_REFERENCE,
             "a later unreadable controller can still refer to it");
}

static void test_col_entry_written(void)
{
    int allOk = 1;
    int sharedAt = -1;

    tr_col_entry_written(&allOk, &sharedAt, 0, 1, 1);
    CHECK(allOk && sharedAt == -1, "a cut write cannot claim the shared body");
    tr_col_entry_written(&allOk, &sharedAt, 1, 0, 0);
    CHECK(!allOk && sharedAt == -1, "a failed write leaves the body unclaimed");
    tr_col_entry_written(&allOk, &sharedAt, 2, 1, 0);
    CHECK(!allOk && sharedAt == 2,
          "a later whole write claims the body without clearing the failure");
    tr_col_entry_written(&allOk, &sharedAt, 3, 0, 0);
    CHECK(!allOk && sharedAt == 2, "a later failure preserves the earlier owner");
}

static void test_col_snap_output_owned(void)
{
    CHECK(tr_col_snap_output_owned(0, 1), "successful tracked child output is removed");
    CHECK(tr_col_snap_output_owned(-1, 1), "failed tracked child output is removed");
    CHECK(!tr_col_snap_output_owned(-2, 1), "the supervisor owns stopped output");
    CHECK(tr_col_snap_output_owned(-2, 0), "ordinary report still removes output");
}

static void test_col_same_path(void)
{
    CHECK(tr_col_same_path("c:\\rdcuinst.log", "C:\\RDCUINST.LOG"),
          "the same full path with different case");
    CHECK(tr_col_same_path("c:\\windows\\temp\\rdcuinst.log",
                           "C:\\WINDOWS\\TEMP\\RDCUINST.LOG"),
          "the same full path in Windows TEMP");
    CHECK(!tr_col_same_path("D:\\RDCUINST.LOG", "C:\\RDCUINST.LOG"),
          "different drives");
    CHECK(!tr_col_same_path("C:\\TEMP\\RDCUINST.LOG", "C:\\RDCUINST.LOG"),
          "different folders");
    CHECK(!tr_col_same_path("C:\\RDCUINST.LOG.TXT", "C:\\RDCUINST.LOG"),
          "different file extensions");
    CHECK(!tr_col_same_path("", ""), "no resolved paths");
}

static void test_col_walk_state(void)
{
    CHECK_EQ(tr_col_walk_state(0, 0), TR_COL_WALK_FAILED, "no root read");
    CHECK_EQ(tr_col_walk_state(3, 0), TR_COL_WALK_COMPLETE, "a complete walk");
    CHECK_EQ(tr_col_walk_state(3, 1), TR_COL_WALK_PARTIAL, "a partial walk");
    CHECK_EQ(tr_col_walk_state(0, 1), TR_COL_WALK_PARTIAL,
             "walk attempted with no readable nodes");
}

static void test_col_wait_ms(void)
{
    CHECK_EQ(tr_col_wait_ms(0UL, 600000UL, 1000UL), 1000UL, "poll Setup once a second");
    CHECK_EQ(tr_col_wait_ms(599000UL, 600000UL, 1000UL), 1000UL, "one second left");
    CHECK_EQ(tr_col_wait_ms(599999UL, 600000UL, 1000UL), 1UL, "wait only to the deadline");
    CHECK_EQ(tr_col_wait_ms(600000UL, 600000UL, 1000UL), 0UL, "deadline reached");
    CHECK_EQ(tr_col_wait_ms(600001UL, 600000UL, 1000UL), 0UL, "deadline passed");
    CHECK_EQ(tr_col_wait_ms(0UL, 0UL, 1000UL), 0UL, "zero-budget cancel polls the gate");
    CHECK_EQ(tr_col_wait_ms(0UL, 300UL, 1000UL), 300UL, "short cancel bounds the gate");
    CHECK_EQ(tr_col_wait_ms(1000UL, 8000UL, 8000UL), 7000UL,
             "the child gets only the stop budget left after the gate");
    CHECK_EQ(tr_col_wait_ms(8000UL, 8000UL, 8000UL), 0UL,
             "the worker only polls when cancellation spent the budget");
}

static void test_col_root_file(void)
{
    char out[32];

    CHECK(tr_col_root_file("C:\\WINDOWS\\system32", "RDCUINST.LOG", out,
                           sizeof(out)) &&
          strcmp(out, "C:\\RDCUINST.LOG") == 0, "C:\\WINDOWS\\system32");
    CHECK(tr_col_root_file("d:\\WINNT\\SYSTEM32\\", "RDCUINST.LOG", out,
                           sizeof(out)) &&
          strcmp(out, "d:\\RDCUINST.LOG") == 0, "a trailing slash, small letter");
    CHECK(!tr_col_root_file("", "RDCUINST.LOG", out, sizeof(out)) &&
          out[0] == '\0', "an unavailable Windows path yields no drive root");
    CHECK(!tr_col_root_file("D:", "RDCUINST.LOG", out, sizeof(out)),
          "a Windows path shorter than the drive root is refused");
    CHECK(tr_col_root_file("E:\\", "RDCUINST.LOG", out, sizeof(out)) &&
          strcmp(out, "E:\\RDCUINST.LOG") == 0, "a root alone");
    CHECK(!tr_col_root_file("\\\\srv\\share\\windows", "RDCUINST.LOG", out,
                            sizeof(out)) && out[0] == '\0', "a UNC path refused");
    CHECK(!tr_col_root_file("WINDOWS\\system", "RDCUINST.LOG", out,
                            sizeof(out)), "a relative path refused");
    CHECK(!tr_col_root_file("C:WINDOWS", "RDCUINST.LOG", out, sizeof(out)),
          "a drive-relative path refused");
    CHECK(!tr_col_root_file("1:\\x", "RDCUINST.LOG", out, sizeof(out)),
          "not a drive letter");
    CHECK(!tr_col_root_file("C:\\WINDOWS", "RDCUINST.LOG", out, 15),
          "a buffer one short");
    CHECK(tr_col_root_file("C:\\WINDOWS", "RDCUINST.LOG", out, 16),
          "a buffer just long enough");
}

static void test_col_end(void)
{
    char buf[128];
    TR_TEXT t;
    int ok[TR_COL_PART_COUNT] = {1, 1, 1, 1, 1};

    tr_text_init(&t, buf, sizeof(buf));
    CHECK(tr_col_end(&t, ok) && strcmp(buf, "\r\nEnd of the report.\r\n") == 0,
          "whole collection");

    ok[TR_COL_PART_CONTROLLERS] = 0;
    ok[TR_COL_PART_REPORT] = 0;
    tr_text_init(&t, buf, sizeof(buf));
    CHECK(!tr_col_end(&t, ok) &&
          strcmp(buf, "\r\nEnd of the report. Incomplete: USB host controllers, device tree.\r\n") == 0,
          "partial walk marks both uses of the model incomplete");

    ok[TR_COL_PART_CONTROLLERS] = 1;
    ok[TR_COL_PART_REPORT] = 1;
    ok[TR_COL_PART_SETUP] = 0;
    tr_text_init(&t, buf, sizeof(buf));
    CHECK(!tr_col_end(&t, ok) &&
          strcmp(buf, "\r\nEnd of the report. Incomplete: Setup log.\r\n") == 0,
          "just the Setup log incomplete");

    ok[TR_COL_PART_END] = 0;
    ok[TR_COL_PART_HEAD] = 0;
    ok[TR_COL_PART_CONTROLLERS] = 0;
    ok[TR_COL_PART_REPORT] = 0;
    tr_text_init(&t, buf, sizeof(buf));
    CHECK(!tr_col_end(&t, ok) &&
          strcmp(buf, "\r\nEnd of the report. Incomplete: "
                      "head, USB host controllers, Setup log, device tree, end.\r\n") == 0,
          "all parts incomplete");
}

static void test_col_shape(void)
{
#define HEAD "RDC USB Tree 0.1.8.0 - report\r\nMade by: /report\r\n\r\n"
#define CONTROLLERS "USB host controllers (1)\r\n"
#define FAILED_CONTROLLERS "USB host controllers\r\n====================\r\n\r\n" \
                           "The devices could not be read.\r\n\r\n"
#define LOG_MARK "  The driver's lines, oldest first:"
#define LOG "rdcuehci driver log\r\n" LOG_MARK "\r\n  (empty)\r\n\r\n"
#define REFERENCE "rdcuehci driver log\r\n" \
                  "  The driver's lines are one log for all its controllers.\r\n"
#define SETUP "Setup's log\r\n\r\n"
#define TREE "The device tree\r\n1 USB device, 0 Thunderbolt/USB4 devices\r\n"
#define END "End of the report."
    static const struct {
        const char *Text;
        int Shape;
        int Bodies;
        const char *Name;
    } cases[] = {
        { HEAD CONTROLLERS LOG REFERENCE SETUP TREE END "\r\n\r\n",
          TR_COL_SHAPE_OK, 1, "whole report has one driver log and a reference" },
        { HEAD FAILED_CONTROLLERS SETUP TREE END
               " Incomplete: USB host controllers, device tree.\r\n",
          TR_COL_SHAPE_OK, 0, "failed walk has a bare controllers heading" },
        { HEAD SETUP FAILED_CONTROLLERS TREE END "\n",
          TR_COL_SHAPE_ORDER, 0, "bare controllers heading after Setup's log" },
        { HEAD "USB host controllers part above\r\n" SETUP TREE END "\n",
          TR_COL_SHAPE_ORDER, 0, "a pointer is not a bare controllers heading" },
        { HEAD CONTROLLERS LOG SETUP TREE END " Incomplete: end.",
          TR_COL_SHAPE_OK, 1, "incomplete report with an end line" },
        { HEAD CONTROLLERS LOG TREE SETUP END "\n",
          TR_COL_SHAPE_ORDER, 1, "tree before Setup's log" },
        { HEAD SETUP CONTROLLERS LOG TREE END "\n",
          TR_COL_SHAPE_ORDER, 0, "controllers after Setup's log" },
        { HEAD CONTROLLERS LOG TREE END "\n",
          TR_COL_SHAPE_ORDER, 1, "missing Setup log part" },
        { "\n" HEAD CONTROLLERS LOG SETUP TREE END "\n",
          TR_COL_SHAPE_ORDER, 1, "head must start at offset zero" },
        { HEAD CONTROLLERS LOG SETUP TREE,
          TR_COL_SHAPE_END, 1, "missing end line" },
        { HEAD CONTROLLERS LOG SETUP TREE END " trailing text\n",
          TR_COL_SHAPE_END, 1, "text after the marker on the same line" },
        { HEAD CONTROLLERS LOG SETUP TREE END "\r\n\r\nextra line\r\n",
          TR_COL_SHAPE_END, 1, "end line is not last" },
        { HEAD CONTROLLERS LOG SETUP TREE END " Incomplete: end.\nextra\n",
          TR_COL_SHAPE_END, 1, "incomplete end line is not last" },
        { HEAD CONTROLLERS LOG LOG SETUP TREE END "\n",
          TR_COL_SHAPE_OK, 2, "duplicated driver log in the controllers part" },
        { HEAD CONTROLLERS LOG SETUP LOG TREE LOG END "\n",
          TR_COL_SHAPE_OK, 1, "body openings outside the controllers part" },
        { HEAD CONTROLLERS "  The controller's log, oldest first:\n"
                           "  Log, oldest record first (16 bytes):\n"
                           "  Log (3 records since the start):\n"
                           "  Note: " LOG_MARK "\n"
               SETUP TREE END "\n",
          TR_COL_SHAPE_OK, 3, "xHCI body openings start their own lines" }
    };
    size_t i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        CHECK(tr_col_shape(cases[i].Text, NULL, NULL) == cases[i].Shape,
              cases[i].Name);
        CHECK(tr_col_log_bodies(cases[i].Text) == cases[i].Bodies, cases[i].Name);
    }
    {
        int count = -1;

        CHECK(tr_col_shape(HEAD CONTROLLERS LOG SETUP TREE LOG END "\n",
                           LOG_MARK, &count) == TR_COL_SHAPE_OK && count == 2,
              "caller can count a marker across the whole report");
    }
#undef HEAD
#undef CONTROLLERS
#undef FAILED_CONTROLLERS
#undef LOG_MARK
#undef LOG
#undef REFERENCE
#undef SETUP
#undef TREE
#undef END
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_scale();
    test_ehci();
    test_xhci();
    test_refusals();
    test_names();
    test_ehci_start_failure();
    test_sfr_layout();
    test_sfr_steps();
    test_sfr_refusals();
    test_sfr_clear();
    test_sfr_port_map_build();
    test_sfr_port_map_text();
    test_sfr_v2_wire();
    test_sfr_init_steps();
    test_sfr_port_outcomes();
    test_down_controller_match();
    test_col_log_tail();
    test_col_log_read_ok();
    test_col_same_path();
    test_col_can_overwrite();
    test_col_shared_log();
    test_col_entry_written();
    test_col_snap_output_owned();
    test_col_walk_state();
    test_col_wait_ms();
    test_col_root_file();
    test_col_end();
    test_col_shape();
    printf("\n%d checks, %d failures\n", checks, failures);
    return failures;
    }
}
