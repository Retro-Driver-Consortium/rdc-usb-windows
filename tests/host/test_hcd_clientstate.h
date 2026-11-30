/*
 * Model of the host fields and calls used by client observation and
 * the D0 keep wait (rdc-usb-core record 0082, R1).
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */
#ifndef TEST_HCD_CLIENTSTATE_H
#define TEST_HCD_CLIENTSTATE_H

#include <stddef.h>
#include "rdcuhost.h"

typedef RDCU_U32 ULONG;
typedef unsigned char KIRQL;
typedef void VOID;

#define PASSIVE_LEVEL 0
#define DISPATCH_LEVEL 2
#define HCD_PNP_STARTED 4
#define KernelMode 0
#define FALSE 0

typedef struct _HCD_DEVICE_PDO {
    struct _HCD_DEVICE_PDO *Sibling;
    struct { int PnpState; } Common;
    int Listed, Reported, Surprised, RemoveReceived, ParentLetGo, Closing;
    int Dormant, FwArmed, ArmNow;
    const void *WaitWakeIrp;
    ULONG UrbsPending;
} HCD_DEVICE_PDO, *PHCD_DEVICE_PDO;

typedef struct { void *DeviceExtension; } DEVICE_OBJECT, *PDEVICE_OBJECT;
typedef struct _HCD_USB_DEVICE { ULONG SlotId; } HCD_USB_DEVICE, *PHCD_USB_DEVICE;
typedef struct { volatile long ResumeKeepPending; int Hc; } XHCI_CORE;
typedef struct { int PdoListLock; XHCI_CORE *Core; } HCD_CONTROLLER, *PHCD_CONTROLLER;
typedef struct { ULONG Millis; } LARGE_INTEGER;

PHCD_USB_DEVICE RdcuXhciDev(RDCU_DEV *handle);
PDEVICE_OBJECT HcdDevicePdoOf(PHCD_USB_DEVICE dev);
void KeAcquireSpinLock(int *lock, KIRQL *saved);
void KeReleaseSpinLock(int *lock, KIRQL saved);
void TestDebug(const char *name, ULONG pending);
#define XHCI_DBG_VALUE(name, value) TestDebug(name, value)

#endif
