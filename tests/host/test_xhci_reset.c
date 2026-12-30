/* rdcuxhci.sys's restore after a port reset: a pipe whose streams the reset
   kept takes transfers again once the driver has closed the streams. The
   restore is rdcu_hcd_cfg.c's, the fence and the submit's test of it are the
   core's (stage_ehci_routes.py).
   SPDX-License-Identifier: GPL-2.0-or-later */
#include <stdio.h>
#include <string.h>

#include "rdcuhost.h"
#include "test_harness.h"

typedef unsigned char UCHAR;
typedef unsigned long ULONG;
typedef void VOID, *PVOID;
typedef struct { ULONG Fenced; } HCD_PIPE_HOST, *PHCD_PIPE_HOST;
typedef struct { PVOID Streams; PHCD_PIPE_HOST Host; } HCD_PIPE, *PHCD_PIPE;
typedef struct { UCHAR Alternate[32]; } HCD_USB_DEVICE, *PHCD_USB_DEVICE;
typedef struct { ULONG Offset; PVOID Record, Handle, Opened; } HCD_RESET_NOTE;
typedef struct {
    ULONG ResetNotes, ResetOpened;
    HCD_RESET_NOTE ResetNote[32];
} HCD_CFG_SLOT, *PHCD_CFG_SLOT;
typedef struct { HCD_CFG_SLOT Slot; } HCD_CONTROLLER, *PHCD_CONTROLLER;

#define HcdCfgSlot(hc, dev) (&(hc)->Slot)
#define XHCI_DBG_VALUE(text, value) ((void)(value))

static HCD_CONTROLLER hc;
static HCD_USB_DEVICE dev;
static HCD_PIPE pipes[2];
static HCD_PIPE_HOST hosts[2];
static UCHAR config[2];

static PHCD_PIPE RdcuXhciPipe(RDCU_PIPE *handle)
{
    return &pipes[(PHCD_PIPE_HOST)(PVOID)handle - hosts];
}

RDCU_STATUS RdcuDevSelectAlt(RDCU_DEV *d, RDCU_U32 iface, RDCU_U32 alt)
{
    (void)d;
    (void)iface;
    (void)alt;
    return RDCU_OK;
}

RDCU_STATUS RdcuDevInfo(RDCU_DEV *d, RDCU_DEV_INFO *info)
{
    (void)d;
    memset(info, 0, sizeof(*info));
    info->Config = config;
    return RDCU_OK;
}

static void core_fence(PHCD_PIPE rec, PHCD_PIPE_HOST ph);

RDCU_STATUS RdcuPipeOpen(RDCU_DEV *d, const RDCU_U8 *ep, RDCU_PIPE **pipe)
{
    ULONG n = (ULONG)(ep - config);

    (void)d;
    core_fence(&pipes[n], &hosts[n]);
    *pipe = (RDCU_PIPE *)(PVOID)&hosts[n];
    return RDCU_OK;
}

#include "xhci_cfg_reset.h"

/* A device with streams open on its first pipe, reset. */
static void Reset(int altered)
{
    ULONG i;

    memset(&hc, 0, sizeof(hc));
    memset(pipes, 0, sizeof(pipes));
    memset(hosts, 0, sizeof(hosts));
    pipes[0].Streams = &pipes[0];
    hc.Slot.ResetNotes = 2;
    for (i = 0; i < 2; i++) {
        pipes[i].Host = &hosts[i];
        hc.Slot.ResetNote[i].Offset = i;
        hc.Slot.ResetNote[i].Record = &pipes[i];
        hc.Slot.ResetNote[i].Handle = &hosts[i];
    }
    CHECK_EQ(altered ? AlteredResetRestore(&hc, &dev, NULL)
                     : HcdCfgResetRestore(&hc, &dev, NULL), RDCU_OK, "restore");
    CHECK_EQ(hc.Slot.ResetOpened, 2, "both pipes opened again");
}

int main(void)
{
    Reset(0);
    CHECK_EQ(core_refuses(&pipes[0], &hosts[0]), 1, "streams open: the pipe itself refused");
    CHECK_EQ(core_refuses(&pipes[1], &hosts[1]), 0, "a pipe without streams taken");
    pipes[0].Streams = NULL;        /* the driver's own close of the streams */
    CHECK_EQ(core_refuses(&pipes[0], &hosts[0]), 0, "streams closed: the pipe taken");
    Reset(1);
    pipes[0].Streams = NULL;
    CHECK_EQ(core_refuses(&pipes[0], &hosts[0]), 1, "altered copy: the pipe stays refused");
    printf("test_xhci_reset: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
