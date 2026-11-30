/*
 * test_csvc.h - the host test's model of what src/wdm/rdcu_hcd_csvc.c
 * reaches of the bus driver (rdcu_hcd.h), when it is built with
 * RDCU_CSVC_HOST: the kit's few types it names, at their widths on the
 * kit (ULONG 32 bits on every target), the controller and the device as
 * types of the model's own (the controller with its register of DMA
 * blocks and that register's lock), and the host functions it rests on, which
 * test_csvc.c defines as recording fakes.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#ifndef TEST_CSVC_H
#define TEST_CSVC_H

#include "rdcuhost.h"

#define VOID void
typedef RDCU_U32 ULONG;
typedef RDCU_I32 LONG;
typedef LONG NTSTATUS;
typedef unsigned char UCHAR;
typedef UCHAR BOOLEAN;
typedef UCHAR *PUCHAR;
typedef UCHAR KIRQL;
typedef KIRQL *PKIRQL;
typedef void *PVOID;
typedef ULONG KSPIN_LOCK;
typedef KSPIN_LOCK *PKSPIN_LOCK;

#ifndef NULL
#define NULL ((void *)0)
#endif

#define NT_SUCCESS(s) (((NTSTATUS)(s)) >= 0)
#define DISPATCH_LEVEL 2
#define UNREFERENCED_PARAMETER(p) ((void)(p))

struct _HCD_DMA_BLOCK;
typedef struct _TEST_DMA_ADAPTER TEST_DMA_ADAPTER;
typedef struct {
    VOID (*PutDmaAdapter)(TEST_DMA_ADAPTER *);
} TEST_DMA_OPERATIONS;
struct _TEST_DMA_ADAPTER {
    const TEST_DMA_OPERATIONS *DmaOperations;
};

typedef struct _HCD_CONTROLLER {
    ULONG Id;
    TEST_DMA_ADAPTER *Dma;
    ULONG DmaKept;
    struct _HCD_DMA_BLOCK *DmaBlocks;
    KSPIN_LOCK DmaBlocksLock;
} HCD_CONTROLLER, *PHCD_CONTROLLER;

typedef struct _HCD_USB_DEVICE {
    ULONG Id;
} HCD_USB_DEVICE, *PHCD_USB_DEVICE;

ULONG HcdIoUrbsIdle(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev);
KIRQL KeGetCurrentIrql(VOID);
VOID HcdThreadWake(PHCD_CONTROLLER hc);
VOID HcdThreadWakeRaised(PHCD_CONTROLLER hc);
PVOID HcdPoolAlloc(ULONG bytes);
VOID HcdPoolFree(PVOID p);
ULONG HcdSerialHold(PHCD_USB_DEVICE dev, PKIRQL serialIrql);
VOID HcdSerialUnhold(KIRQL serialIrql);
/* The presentation's host side (rdcu_hcd.h, design record 0060, step W5),
 * with its outcomes' values. */
#define HCD_PRESENT_MADE        0UL
#define HCD_PRESENT_DEFERRED    1UL
#define HCD_PRESENT_FAILED      2UL
ULONG HcdPdoPresent(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev, RDCU_DEV *handle,
                    ULONG generation);
ULONG HcdPdoAbsent(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev);
ULONG HcdPdoGroupHeld(PHCD_CONTROLLER hc, ULONG serial);
ULONG HcdPdoRefunction(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev);
VOID HcdPdoDormantAll(PHCD_CONTROLLER hc);
/* The port reset's upcalls' bodies (rdcu_hcd_cfg.c; design record 0060,
 * section 17.3). */
VOID HcdCfgResetBegin(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                      RDCU_DEV *rdev);
RDCU_STATUS HcdCfgResetRestore(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                               RDCU_DEV *rdev);
VOID HcdCfgResetEnd(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                    RDCU_STATUS status);
VOID KeAcquireSpinLock(PKSPIN_LOCK lock, PKIRQL irql);
VOID KeReleaseSpinLock(PKSPIN_LOCK lock, KIRQL irql);
PVOID HcdDmaBlockAlloc(PHCD_CONTROLLER hc, ULONG bytes, RDCU_DEVADDR *pa);
VOID HcdDmaBlockFree(PHCD_CONTROLLER hc, ULONG bytes, RDCU_DEVADDR pa,
                     PVOID va);
VOID HcdDmaBlockKeep(PHCD_CONTROLLER hc, ULONG bytes);
BOOLEAN HcdDmaBlocksRelease(PHCD_CONTROLLER hc);
/* The device's gate (rdcu_hcd_io.c, design record 0060, step W4) and the
 * release's hold over it (rdc-usb-core's record 0065, section 14). */
VOID HcdIoGateClose(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev);
VOID HcdIoGateOpen(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev);
VOID HcdCfgReleaseEnter(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev);
VOID HcdCfgReleaseLeave(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev);

#endif /* TEST_CSVC_H */
