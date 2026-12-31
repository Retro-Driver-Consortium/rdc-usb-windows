#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Include the real adapter to set up a pipe with preallocated bounce
   storage and inspect its slot after the class transfer is detached. */
#include "../msbv/adapt/rdcuclad.c"

static RDCU_XFER *Pending;
static unsigned Cancels, Resets, Completions, Checks, Failures;
static RDCUCL_STATUS CompletionStatus;

#define CHECK(expr) do { \
    Checks++; \
    if (!(expr)) { \
        printf("FAIL line %d: %s\n", __LINE__, #expr); \
        Failures++; \
    } \
} while (0)

RDCU_STATUS RdcuXferSubmit(RDCU_PIPE *pipe, RDCU_XFER *xfer)
{
    CHECK(Pending == NULL && xfer->Pipe == pipe);
    Pending = xfer;
    return RDCU_OK;
}

RDCU_STATUS RdcuXferCancel(RDCU_PIPE *pipe)
{
    CHECK(Pending != NULL && Pending->Pipe == pipe);
    Cancels++;
    return RDCU_E_IO;
}

RDCU_STATUS RdcuPipeReset(RDCU_PIPE *pipe)
{
    Resets++;
    return RDCU_OK;
}

RDCU_U32 RdcuSvcAtomicXchg(volatile RDCU_U32 *p, RDCU_U32 value)
{
    RDCU_U32 old = *p;
    *p = value;
    return old;
}

RDCU_TOKEN RdcuSvcCtlLock(RDCU_HOST *host)
{
    return 0;
}

void RdcuSvcCtlUnlock(RDCU_HOST *host, RDCU_TOKEN token)
{
}

static void Unexpected(void)
{
    puts("FAIL unexpected core or host call");
    exit(1);
}

/* Other entry points in the included adapter are outside this fixture. */
RDCU_U32 RdcuXferCancelRequest(RDCU_PIPE *pipe) { Unexpected(); return 0; }
static ULONG IsoLimit, IsoCloses, LiveAllocs;
static int IsoPipe;

RDCU_STATUS RdcuPipeClose(RDCU_PIPE *pipe)
{
    CHECK(pipe == (RDCU_PIPE *)&IsoPipe && IsoLimit != 0);
    IsoCloses++;
    return RDCU_OK;
}
RDCU_STATUS RdcuPipeOpen(RDCU_DEV *dev, const RDCU_U8 *ep, RDCU_PIPE **pipe)
{
    (void)dev;
    CHECK(ep[3] == AD_EP_ISO && IsoLimit != 0);
    *pipe = (RDCU_PIPE *)&IsoPipe;
    return RDCU_OK;
}
RDCU_STATUS RdcuPipeIsoInfo(RDCU_PIPE *pipe, RDCU_ISO_INFO *info)
{
    CHECK(pipe == (RDCU_PIPE *)&IsoPipe && IsoLimit != 0);
    info->MaxPackets = IsoLimit;
    return RDCU_OK;
}
RDCU_STATUS RdcuDevInfo(RDCU_DEV *dev, RDCU_DEV_INFO *info)
{
    Unexpected();
    return RDCU_E_IO;
}
RDCU_STATUS RdcuDevSelectAlt(RDCU_DEV *dev, RDCU_U32 number, RDCU_U32 alternate)
{
    Unexpected();
    return RDCU_E_IO;
}
RDCU_STATUS RdcuDevReset(RDCU_DEV *dev, RDCU_U32 kind) { Unexpected(); return RDCU_E_IO; }
RDCU_PIPE *RdcuDevPipe0(RDCU_DEV *dev) { Unexpected(); return NULL; }
RDCU_U32 RdcuDevControl(RDCU_DEV *dev, const RDCU_U8 *setup, RDCU_U32 len,
                        RDCU_U32 policy, RDCU_U32 *bytes)
{
    Unexpected();
    return 0;
}
RDCU_U32 RdcuDevControlData(RDCU_DEV *dev, void *buffer, RDCU_U32 max)
{
    Unexpected();
    return 0;
}
RDCU_STATUS RdcuCtlFrame(RDCU_CTL *ctl, RDCU_FRAME *now) { Unexpected(); return RDCU_E_IO; }
void *RdcuSvcMemAlloc(RDCU_SIZE size)
{
    void *p = calloc(1, size);

    CHECK(IsoLimit != 0 && p != NULL);
    if (p != NULL) LiveAllocs++;
    return p;
}
void RdcuSvcMemFree(void *p)
{
    if (p != NULL) {
        CHECK(LiveAllocs != 0);
        LiveAllocs--;
        free(p);
    }
}
void *RdcuSvcDmaAlloc(RDCU_HOST *host, RDCU_SIZE size, RDCU_SIZE align,
                      RDCU_SIZE boundary, RDCU_DEVADDR *devaddr)
{
    (void)host;
    (void)align;
    (void)boundary;
    *devaddr = 0x1000;
    return RdcuSvcMemAlloc(size);
}
void RdcuSvcDmaFree(RDCU_HOST *host, void *p, RDCU_SIZE size)
{
    (void)host;
    (void)size;
    RdcuSvcMemFree(p);
}
RDCU_U32 RdcuSvcClockMs(void) { Unexpected(); return 0; }
RDCU_BOOL RdcuSvcLogLine(const char *text) { Unexpected(); return RDCU_FALSE; }
void RdcuSvcEventInit(RDCU_HOST *host, RDCU_EVENT *ev, RDCU_U32 kind) { Unexpected(); }
void RdcuSvcEventSet(RDCU_HOST *host, RDCU_EVENT *ev) { Unexpected(); }
RDCU_U32 RdcuSvcEventWait(RDCU_HOST *host, RDCU_EVENT *ev, RDCU_U32 ms)
{
    Unexpected();
    return 0;
}

static void Complete(RDCUCL_XFER *xfer)
{
    Completions++;
    CompletionStatus = xfer->Status;
}

static void FailedAbort(RDCUCL_STATUS (*operation)(RDCUCL_PIPE *),
                        RDCU_BOOL keptNotice)
{
    AD_UDEV device;
    RDCUCL_DEV function;
    RDCUCL_PIPE pipe;
    AD_SLOT slot;
    RDCUCL_XFER xfer;
    unsigned char client[1] = {0x5a}, bounce[1] = {0};
    int corePipe;

    memset(&device, 0, sizeof(device));
    memset(&function, 0, sizeof(function));
    memset(&pipe, 0, sizeof(pipe));
    memset(&slot, 0, sizeof(slot));
    memset(&xfer, 0, sizeof(xfer));
    Pending = NULL;
    Cancels = Resets = Completions = 0;
    CompletionStatus = RDCUCL_OK;

    function.U = &device;
    pipe.Dev = &function;
    pipe.Core = (RDCU_PIPE *)&corePipe;
    pipe.Magic = AD_PIPE_MAGIC;
    pipe.State = AD_OPEN;
    pipe.Type = AD_EP_BULK;
    pipe.Slots = pipe.Free = &slot;
    pipe.SlotCount = 1;
    pipe.MaxLength = pipe.SegMax = sizeof(bounce);
    slot.Pipe = &pipe;
    slot.Bounce = bounce;
    xfer.Pipe = &pipe;
    xfer.Complete = Complete;
    xfer.Length = sizeof(client);
    xfer.Buffer = client;

    CHECK(RdcuClXferSubmit(&xfer) == RDCUCL_OK);
    CHECK(Pending == &slot.X && slot.InCore && slot.Word == AD_OWNER);
    CHECK(operation(&pipe) == RDCUCL_E_FAILED);
    CHECK(Cancels == 1 && Resets == 0);
    CHECK(Completions == 1 && CompletionStatus == RDCUCL_E_CANCELLED);
    CHECK(pipe.Held && pipe.Owner == NULL && pipe.Outstanding == 0);
    CHECK(slot.Word == AD_ORPHAN && slot.InCore && slot.Xfer == NULL);
    CHECK(pipe.Free == NULL && Pending == &slot.X);
    CHECK(slot.X.Buffer == bounce && slot.X.Context == &slot && bounce[0] == client[0]);
    CHECK(RdcuClXferSubmit(&xfer) == RDCUCL_E_REFUSED);

    if (keptNotice) {
        CHECK(RdcuClAcXferKept(&slot.X) == RDCU_TRUE);
        Pending = NULL;
        CHECK(Completions == 1 && CompletionStatus == RDCUCL_E_CANCELLED);
        CHECK(pipe.Held && pipe.Owner == NULL && pipe.Outstanding == 0);
        CHECK(slot.Word == AD_ORPHAN && slot.InCore && slot.Xfer == NULL);
        CHECK(pipe.Free == NULL && pipe.Slots == &slot && slot.Pipe == &pipe);
        CHECK(slot.Bounce == bounce && slot.X.Buffer == bounce && slot.X.Context == &slot);
        CHECK(AdAnyKept(&pipe));
        CHECK(RdcuClXferSubmit(&xfer) == RDCUCL_E_REFUSED && Pending == NULL);
        return;
    }

    if (Pending == &slot.X) {
        Pending->Status = RDCU_E_CANCELLED;
        Pending->Complete(Pending);
        Pending = NULL;
    }
    CHECK(Completions == 1);
    CHECK(!slot.InCore && slot.Word == AD_ORPHAN && pipe.Free == NULL);
    CHECK(RdcuClXferSubmit(&xfer) == RDCUCL_E_REFUSED);
}

static void FixedIsoOpen(ULONG limit)
{
    static const UCHAR config[] = {
        9, 2, 25, 0, 1, 1, 0, 0x80, 50,
        9, 4, 0, 0, 1, 1, 0, 0, 0,
        7, 5, 0x81, 1, 0, 4, 1
    };
    AD_UDEV device;
    RDCUCL_DEV function;
    RDCUCL_PIPE_CAPS caps;
    RDCUCL_PIPE *pipe;

    memset(&device, 0, sizeof(device));
    memset(&function, 0, sizeof(function));
    memset(&caps, 0, sizeof(caps));
    device.Config = config;
    device.ConfigLength = sizeof(config);
    function.U = &device;
    function.Magic = AD_DEV_MAGIC;
    function.Mask[0] = 1;
    caps.Transfers = 1;
    caps.MaxLength = 65536;
    caps.MaxPackets = IsoLimit = limit;
    IsoCloses = 0;
    CHECK(RdcuClPipeOpen(&function, config + 18, &caps, &pipe) == RDCUCL_OK);
    CHECK(pipe != NULL && pipe->MaxPackets == limit && pipe->Slots[0].Iso != NULL);
    if (pipe != NULL) {
        AdFreePipe(pipe);
        function.Pipes = NULL;
    }
    CHECK(LiveAllocs == 0 && IsoCloses == 0);
    caps.MaxPackets++;
    CHECK(RdcuClPipeOpen(&function, config + 18, &caps, &pipe) == RDCUCL_E_PARAM);
    CHECK(pipe == NULL && LiveAllocs == 0 && IsoCloses == 1);
    IsoLimit = 0;
}

#include "test_msbv_settings.inc"

static void TestSettings(void)
{
    RDCU_SETTING rows[RDCU_SET_COUNT];
    RDCU_SETTING *ete = &rows[RDCU_SET_XHCI_EXTENDED_TBC];

    RDCU_SETTING *queue = &rows[RDCU_SET_ISO_QUEUE_MS];
    RDCU_SETTING *align = &rows[RDCU_SET_XHCI_PACKET_ALIGN];
    RDCU_SETTING *readback = &rows[RDCU_SET_XHCI_DOORBELL_READBACK];

    queue->Id = 0;
    queue->Value = 1;
    queue->State = RDCU_SET_FOUND;
    RdcuMsBhSettings(rows);
    CHECK(RDCU_SET_COUNT == 13 && RDCU_SET_TABLE_VERSION == 7);
    CHECK(ete->Id == 8 && ete->State == RDCU_SET_ABSENT && ete->Value == 0);
    CHECK(queue->Id == 9 && queue->State == RDCU_SET_ABSENT && queue->Value == 0);
    CHECK(align->Id == 10 && align->State == RDCU_SET_ABSENT && align->Value == 1);
    CHECK(readback->Id == 11 && readback->State == RDCU_SET_ABSENT && readback->Value == 1);
    CHECK(rows[RDCU_SET_ISO_BEFORE_INTERRUPT].Id == 12 &&
          rows[RDCU_SET_ISO_BEFORE_INTERRUPT].State == RDCU_SET_ABSENT &&
          rows[RDCU_SET_ISO_BEFORE_INTERRUPT].Value == 1);
}

int main(void)
{
    FailedAbort(RdcuClPipeCancel, RDCU_FALSE);
    FailedAbort(RdcuClPipeReset, RDCU_FALSE);
    FailedAbort(RdcuClPipeCancel, RDCU_TRUE);
    TestSettings();
    FixedIsoOpen(62);
    FixedIsoOpen(112);
    /* The 64 KiB unstaged pool, legacy page and wide page counts. */
    FixedIsoOpen(2);
    FixedIsoOpen(5);
    FixedIsoOpen(29);
    printf("%u checks, %u failures\n", Checks, Failures);
    return Failures != 0;
}
