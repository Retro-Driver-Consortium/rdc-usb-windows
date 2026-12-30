/*
 * test_xhci_imod.c - the interrupt moderation interval of rdcuxhci.sys
 * (issue 0125): the driver's own read of RdcUsbXhciImodInterval250ns, the
 * pinned core's choice from it, and what the driver's three reports then say
 * the registry gave.
 */

#include <stdio.h>
#include <string.h>
#include "test_harness.h"

typedef unsigned long ULONG;
typedef long NTSTATUS;

#define STATUS_SUCCESS                  0L
#define STATUS_OBJECT_NAME_NOT_FOUND    ((NTSTATUS)0xC0000034UL)
#define STATUS_OBJECT_TYPE_MISMATCH     ((NTSTATUS)0xC0000024UL)
#define NT_SUCCESS(status)              ((status) >= 0)
#define MP_STATUS_SUCCESS               0
#define MP_STATUS_FAILURE               1
#define HCD_VALUE_IMOD                  0
#define XHQ_FLD_IMOD_STATUS             0
#define XHQ_FLD_IMOD_REQUESTED          1

#include "xhci_imod_core.h"

typedef struct { ULONG ImodStatus, ImodRequested; } EXT;
typedef struct { EXT Hc; } CORE;
typedef struct { CORE *Core; ULONG ImodAbsent; } CTL;

static NTSTATUS readStatus;
static ULONG readValue;
static ULONG noted[2];

static NTSTATUS hcdReadDword(CTL *hc, int name, ULONG *value)
{
    (void)hc;
    (void)name;
    if (NT_SUCCESS(readStatus)) {
        *value = readValue;
    }
    return readStatus;
}

static void XhciLogNote(EXT *ext, const char *name, ULONG value)
{
    (void)ext;
    noted[strcmp(name, "imod.requested") == 0] = value;
}

int main(void)
{
    static const struct {
        NTSTATUS Status;
        ULONG Value, Interval, Said, SaidValue;
        const char *What;
    } c[] = {
        { STATUS_OBJECT_NAME_NOT_FOUND, 0, 160, 1, 0, "absent, as from the F6 image" },
        { STATUS_SUCCESS, 160, 160, 0, 160, "as the INFs write it" },
        { STATUS_SUCCESS, 40, 40, 0, 40, "another value" },
        { STATUS_SUCCESS, 10, 10, 0, 10, "the lowest" },
        { STATUS_SUCCESS, 4000, 4000, 0, 4000, "the highest" },
        { STATUS_SUCCESS, 0, 4000, 0, 0, "0" },
        { STATUS_SUCCESS, 9, 4000, 0, 9, "too low" },
        { STATUS_SUCCESS, 4001, 4000, 0, 4001, "too high" },
        { STATUS_OBJECT_TYPE_MISMATCH, 0, 4000, 1, 0, "another type" }
    };
    CORE core;
    CTL ctl;
    CTL *hc = &ctl;
    EXT *ext = &core.Hc;
    EXT head, perf;
    EXT *header = &head, *r = &perf;
    ULONG fields[2];
    ULONG imod;
    NTSTATUS status;
    int i;

    ctl.Core = &core;
    for (i = 0; i < (int)(sizeof(c) / sizeof(c[0])); i++) {
        /* the previous start's choice does not stay */
        ctl.ImodAbsent = c[i].Status != STATUS_OBJECT_NAME_NOT_FOUND;
        readStatus = c[i].Status;
        readValue = c[i].Value;
#include "xhci_imod_read.h"
#include "xhci_imod_report.h"
        CHECK_EQ(XhciImodIntervalChoose(ext->ImodStatus, ext->ImodRequested),
                 c[i].Interval, c[i].What);
        CHECK(noted[0] == c[i].Said && noted[1] == c[i].SaidValue, c[i].What);
        CHECK(head.ImodStatus == c[i].Said && head.ImodRequested == c[i].SaidValue, c[i].What);
        CHECK(perf.ImodStatus == c[i].Said && perf.ImodRequested == c[i].SaidValue, c[i].What);
        CHECK(fields[0] == c[i].Said && fields[1] == c[i].SaidValue, c[i].What);
    }
    printf("test_xhci_imod: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
