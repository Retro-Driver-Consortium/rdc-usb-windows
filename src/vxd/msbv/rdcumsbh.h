/*
 * rdcumsbh.h - the VMM host of RDCUMSBV.VXD's polled build of the controller
 * cores (design record 0049, section 13.4): the host's record of each
 * controller, and the services of rdc-usb-core's host contract (rdcuhost.h)
 * it defines. Included by rdcumsbh.c and rdcumsbo.c; not by the probe's
 * rdcumsbv.c, which shares nothing of the cores.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#ifndef RDCUMSBH_H
#define RDCUMSBH_H

#include "rdcuhost.h"

#define RDCUMS_BH_HCS       16u     /* controllers served at once */
#define RDCUMS_BH_MAGIC     0x4448534DUL    /* 'MSHD' */

/* A controller's state in this host (design record 0049, section 13.3). */
#define RDCUMS_BH_FOUND     0u      /* found by the scan, not created */
#define RDCUMS_BH_CREATED   1u      /* RdcuCtlCreate answered RDCU_OK */
#define RDCUMS_BH_STARTED   2u      /* RdcuCtlStart answered RDCU_OK */
#define RDCUMS_BH_FAILED    3u      /* a start failed, not started again */
#define RDCUMS_BH_FREED     4u      /* RdcuCtlDestroy made at the end */

/* The controller type, from its PCI class (rdcuhost.h, RDCU_PCI_CLASS_*). */
#define RDCUMS_BH_UHCI      0u
#define RDCUMS_BH_OHCI      1u
#define RDCUMS_BH_EHCI      2u
#define RDCUMS_BH_XHCI      3u

struct RdcuHost {
    RDCU_U32            magic;      /* RDCUMS_BH_MAGIC */
    RDCU_U32            bdf;        /* (bus << 8) | (device << 3) | function */
    RDCU_U32            type;       /* RDCUMS_BH_UHCI to RDCUMS_BH_XHCI */
    RDCU_PCI_ID         id;
    volatile void      *regs;       /* the memory window mapped; NULL for UHCI's ports */
    RDCU_U32            bar;        /* UHCI: the I/O base; else 0 */
    RDCU_U32            bar_len;
    RDCU_U32            pci_cmd;    /* the Command register as first read */
    RDCU_CTL           *ctl;
    RDCU_U32            state;      /* RDCUMS_BH_* */
    RDCU_STATUS         status;     /* the last create or start's answer */
    volatile RDCU_U32   cancel;     /* RDCU_CANCEL_* */
    RDCU_U32            lock_depth, poll_depth, stage_depth, timer_depth;
    volatile RDCU_U32   kick;
    volatile RDCU_U32   wake;
    RDCU_U32            defer_set, defer_due;
    RDCU_U32            work_last, not_before;
    /* the work entry's own stack (record 0007's park): RDCUMS_BH_W_* */
    RDCU_U32            work_state;
    RDCU_U32           *work_stack;     /* RDCUMS_BH_WORK_STACK bytes, from the heap */
    RDCU_U32            work_sp, core_sp;
    RDCU_U32            work_ret, work_nb;  /* RdcuCtlWork's answer once it returned */
    RDCU_U32            park_nb;        /* the parked wait's end */
    void               *park_ev;        /* the parked wait's event, or NULL */
    RDCU_U32            call_t0;        /* the clock at this call's entry or resume */
    RDCU_U32            parks;
    RDCU_STARTED        started;
    RDCU_U32            dma_kept;
    RDCU_U32            failed, fail_reason;
    RDCU_U32            kept_xfers, kept_done;
    RDCU_U32            polled_told;
    RDCU_U32            steps[4];
};

/* The controllers and the devices the cores presented. */
extern struct RdcuHost RdcuMsBhHcs[RDCUMS_BH_HCS];
extern RDCU_U32 RdcuMsBhN;

#define RDCUMS_BH_DEVS      64u
struct RdcuMsBhDev {
    RDCU_DEV           *dev;       /* NULL: the entry is free */
    struct RdcuHost    *host;
    RDCU_U32            gen;
};
extern struct RdcuMsBhDev RdcuMsBhDevs[RDCUMS_BH_DEVS];

/* The class side's binding (rdcuclcb.c), set by the body (rdcumsbo.c)
   before the first start; its entries are rdcuclch.h's and rdcuclcb.h's.
   present: RdcuClCbPresent. absent/absent_done: RdcuClCbAbsent/AbsentDone.
   reset_begin/restore/end: the adapter's RdcuClAcReset*. xfer_kept: the
   adapter's RdcuClAcXferKept. service: RdcuClCbService. tick:
   RdcuClCbTick. */
struct RdcuMsBhBind {
    RDCU_STATUS (*present)(RDCU_HOST *host, RDCU_DEV *dev);
    RDCU_U32    (*absent)(RDCU_HOST *host, RDCU_DEV *dev);
    RDCU_BOOL   (*absent_done)(RDCU_HOST *host, RDCU_U32 ticket);
    void        (*reset_begin)(RDCU_DEV *dev);
    RDCU_STATUS (*reset_restore)(RDCU_DEV *dev);
    void        (*reset_end)(RDCU_DEV *dev, RDCU_STATUS status);
    RDCU_BOOL   (*xfer_kept)(RDCU_XFER *xfer);
    void        (*service)(void);
    void        (*tick)(void);
};
extern struct RdcuMsBhBind RdcuMsBhBind;

/* rdcumsbh.c: the host's own entries, called by the body (rdcumsbo.c). */
void RdcuMsBhSettings(RDCU_SETTING *T);  /* the settings table (question 815) */
void RdcuMsBhClock(void);           /* the PIT's clock, called from the work loop */
RDCU_U32 RdcuMsBhClockMs(void);     /* milliseconds since Device_Init */
RDCU_U32 RdcuMsBhClockStep(RDCU_U32 Ms); /* the system time's step, 1..16, 0 refused */
void RdcuMsBhStallUs(RDCU_U32 Us);  /* a busy wait by the PIT */
void RdcuMsBhLog(const char *Text); /* a line to the debug port */
RDCU_U32 RdcuMsBhPass(void);        /* one pass of the work entries; 1 owed again */
RDCU_U32 RdcuMsBhParked(void);      /* the work entries parked on their own stacks */
extern RDCU_HOST *RdcuMsBhPresenter; /* the controller whose presentation to the class runs, or NULL */
#define RDCUMS_BH_WORK_STACK 16384u /* bytes of each work entry's own stack (record 0007's figure) */
RDCU_BOOL RdcuMsBhAddDev(struct RdcuHost *H, RDCU_DEV *Dev);
void RdcuMsBhDropDev(struct RdcuHost *H, RDCU_DEV *Dev);

void RdcuMsBhEnter(void);
void RdcuMsBhLeave(void);
extern RDCU_U32 RdcuMsBhDeadline;
int RdcuMsBhExpired(void);

#endif
