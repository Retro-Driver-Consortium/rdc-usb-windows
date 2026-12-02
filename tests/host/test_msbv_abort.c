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
RDCU_STATUS RdcuPipeClose(RDCU_PIPE *pipe) { Unexpected(); return RDCU_E_IO; }
RDCU_STATUS RdcuPipeOpen(RDCU_DEV *dev, const RDCU_U8 *ep, RDCU_PIPE **pipe)
{
    Unexpected();
    return RDCU_E_IO;
}
RDCU_STATUS RdcuPipeIsoInfo(RDCU_PIPE *pipe, RDCU_ISO_INFO *info)
{
    Unexpected();
    return RDCU_E_IO;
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
void *RdcuSvcMemAlloc(RDCU_SIZE size) { Unexpected(); return NULL; }
void RdcuSvcMemFree(void *p) { Unexpected(); }
void *RdcuSvcDmaAlloc(RDCU_HOST *host, RDCU_SIZE size, RDCU_SIZE align,
                      RDCU_SIZE boundary, RDCU_DEVADDR *devaddr)
{
    Unexpected();
    return NULL;
}
void RdcuSvcDmaFree(RDCU_HOST *host, void *p, RDCU_SIZE size) { Unexpected(); }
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

int main(void)
{
    FailedAbort(RdcuClPipeCancel, RDCU_FALSE);
    FailedAbort(RdcuClPipeReset, RDCU_FALSE);
    FailedAbort(RdcuClPipeCancel, RDCU_TRUE);
    printf("%u checks, %u failures\n", Checks, Failures);
    return Failures != 0;
}
