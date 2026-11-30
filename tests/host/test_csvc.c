/*
 * test_csvc.c - the host test of src/wdm/rdcu_hcd_csvc.c, the contract's
 * services rdc-usb-core's record 0050, pair 6 asks of the bus driver
 * (rdcuhost.h at 0.11). Built with RDCU_CSVC_HOST against the model of
 * test_csvc.h: each host function the services rest on is a fake here that
 * records its arguments and answers what the case sets, so each case holds
 * what the service passes down and what it makes of the answer, the
 * contract's form beside the interim one: the absent-done answer the
 * inverse of HcdPdoGroupHeld for the same ticket, each polarity; the
 * serial hold balanced by its unhold, the IRQL its acquire found given
 * back; the presentation's status, its deferred success and the
 * generation it hands down with the handle (design record 0060, step W5);
 * memory zeroed, and a size the pool
 * cannot carry refused (the amd64 leg); since rdc-usb-core's record 0058,
 * step 5, the controller's DMA blocks: a block as the adapter gives it,
 * one moved to its boundary or alignment inside a larger buffer, each
 * zeroed and freed whole with its device address; the contract's rules
 * broken and the adapter's or pool's refusal, nothing held; the release
 * charging each block left kept once, a register a controller; the
 * release's hold (rdc-usb-core's record 0065, section 14), the device's
 * gate closed at its Enter and opened at its Leave.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcu_nodialog.h"

#include <stdio.h>
#include "test_csvc.h"
#include "rdcuxhc.h"

static int checks;
static int failures;

static void check(int ok, const char *what)
{
    checks++;
    if (!ok) {
        failures++;
        printf("FAIL: %s\n", what);
    }
}

/* ------------------------------------------------------------------ */
/* The fakes                                                           */
/* ------------------------------------------------------------------ */

#define POOL_BYTES 64U
#define POOL_FILL 0xA5U

static PHCD_CONTROLLER lastHc;
static PHCD_USB_DEVICE lastDev;
static int wakes;
static int allocs;
static int frees;
static int holds;
static int unholds;
static int creates;
static int gones;
static int existsAsked;
static int represents;
static int dormants;

static UCHAR pool[POOL_BYTES + 1U];
static ULONG askedBytes;
static PVOID freed;
static int poolFail;

static int lockHeld;
static int lockFaults;
static KIRQL irqlNow;
static KIRQL unholdIrql;
static ULONG uniqueAnswer;

static ULONG presentOutcome;
static RDCU_DEV *lastHandle;
static ULONG lastGeneration;
static int recordsAsked;
static int infosAsked;
static RDCU_DEV *infoHandle;
static RDCU_STATUS infoStatus;
static RDCU_U32 infoGen;
static ULONG goneTicket;
static ULONG liveGroup;
static ULONG askedSerial;
static ULONG representCount;

static int raisedWakes;

static int calls(void)
{
    return wakes + raisedWakes + allocs + frees + holds + unholds + creates +
           gones + existsAsked + represents + dormants;
}

/* The IRQL the code runs at: the serial lock's fake raises and lowers it,
 * and the wake's case sets it. */
KIRQL KeGetCurrentIrql(VOID)
{
    return irqlNow;
}

VOID HcdThreadWake(PHCD_CONTROLLER hc)
{
    wakes++;
    lastHc = hc;
}

VOID HcdThreadWakeRaised(PHCD_CONTROLLER hc)
{
    raisedWakes++;
    lastHc = hc;
}


/* The controller's DMA blocks (rdc-usb-core's record 0058, step 5): the
 * adapter's common buffers handed out from a script of device addresses,
 * each at the place of a fake memory its address's low 20 bits name and
 * filled first, so a zeroing that stops short shows; the frees and keeps
 * recorded; the register's lock taken and let go in pairs, and never held
 * across a call down. The register's records come from their own fake
 * pool while dmaRecs is set, each record a fresh one, so that a record
 * left linked by mistake never makes the register a loop. */
#define DMA_MEM_BYTES 0x100000UL
#define DMA_FILL 0x5AU
#define DMA_SCRIPT 8
#define REC_BYTES 64U
#define RECS 32

static UCHAR dmaMem[DMA_MEM_BYTES];
static RDCU_DEVADDR dmaScript[DMA_SCRIPT];
static int dmaNext;
static int dmaAllocs;
static ULONG dmaAskedBytes[DMA_SCRIPT];
static int dmaFrees;
static ULONG dmaFreedBytes;
static RDCU_DEVADDR dmaFreedPa;
static PVOID dmaFreedVa;
static int dmaKeeps;
static ULONG dmaKeptBytes;
static PHCD_CONTROLLER dmaHc;
static int dmaLockHeld;
static int dmaLockFaults;
static int dmaRecs;
static UCHAR recMem[RECS][REC_BYTES];
static int recNext;
static int recBase;
static int recFrees;

PVOID HcdDmaBlockAlloc(PHCD_CONTROLLER hc, ULONG bytes, RDCU_DEVADDR *pa)
{
    RDCU_DEVADDR at;
    ULONG i;

    dmaHc = hc;
    if (dmaLockHeld) {
        dmaLockFaults++;
    }
    if (dmaAllocs < DMA_SCRIPT) {
        dmaAskedBytes[dmaAllocs] = bytes;
    }
    dmaAllocs++;
    if (dmaNext >= DMA_SCRIPT || dmaScript[dmaNext] == 0) {
        return NULL;
    }
    at = dmaScript[dmaNext++];
    if ((at & 0xFFFFFUL) + bytes > DMA_MEM_BYTES) {
        return NULL;
    }
    for (i = 0; i < bytes; i++) {
        dmaMem[(at & 0xFFFFFUL) + i] = (UCHAR)DMA_FILL;
    }
    *pa = at;
    return &dmaMem[at & 0xFFFFFUL];
}

VOID HcdDmaBlockFree(PHCD_CONTROLLER hc, ULONG bytes, RDCU_DEVADDR pa, PVOID va)
{
    dmaHc = hc;
    if (dmaLockHeld) {
        dmaLockFaults++;
    }
    dmaFrees++;
    dmaFreedBytes = bytes;
    dmaFreedPa = pa;
    dmaFreedVa = va;
}

VOID HcdDmaBlockKeep(PHCD_CONTROLLER hc, ULONG bytes)
{
    dmaHc = hc;
    if (dmaLockHeld) {
        dmaLockFaults++;
    }
    dmaKeeps++;
    dmaKeptBytes += bytes;
}

VOID KeAcquireSpinLock(PKSPIN_LOCK lock, PKIRQL irql)
{
    if (dmaLockHeld || *lock != 0) {
        dmaLockFaults++;
    }
    dmaLockHeld = 1;
    *lock = 1;
    *irql = 0;
}

VOID KeReleaseSpinLock(PKSPIN_LOCK lock, KIRQL irql)
{
    if (!dmaLockHeld || *lock != 1 || irql != 0) {
        dmaLockFaults++;
    }
    dmaLockHeld = 0;
    *lock = 0;
}

/* Fills the whole block, and the byte after it, so a zeroing that stops
 * short or runs over shows. A count past the block answers none. */
PVOID HcdPoolAlloc(ULONG bytes)
{
    ULONG i;

    if (dmaRecs) {
        if (dmaLockHeld) {
            dmaLockFaults++;
        }
        if (poolFail || recNext >= RECS || bytes > REC_BYTES) {
            return NULL;
        }
        return recMem[recNext++];
    }
    allocs++;
    askedBytes = bytes;
    if (poolFail || bytes > POOL_BYTES) {
        return NULL;
    }
    for (i = 0; i <= POOL_BYTES; i++) {
        pool[i] = (UCHAR)POOL_FILL;
    }
    return pool;
}

VOID HcdPoolFree(PVOID p)
{
    if (dmaRecs) {
        if (dmaLockHeld) {
            dmaLockFaults++;
        }
        recFrees++;
        return;
    }
    frees++;
    freed = p;
}

/* The serial lock: one holder; the acquire stores the IRQL it found and
 * raises to DISPATCH_LEVEL (2), the release returns to the IRQL given. */
ULONG HcdSerialHold(PHCD_USB_DEVICE dev, PKIRQL serialIrql)
{
    holds++;
    lastDev = dev;
    if (lockHeld) {
        lockFaults++;
    }
    lockHeld = 1;
    *serialIrql = irqlNow;
    irqlNow = 2;
    return uniqueAnswer;
}

VOID HcdSerialUnhold(KIRQL serialIrql)
{
    unholds++;
    if (!lockHeld) {
        lockFaults++;
    }
    lockHeld = 0;
    unholdIrql = serialIrql;
    irqlNow = serialIrql;
}

/* The xHCI part's record of a handle (rdcuxhc.h): the model's record one
 * before the handle, as the adapter lays the host part out after it;
 * counted, so a case sees the record asked for. */
struct _HCD_USB_DEVICE *RdcuXhciDev(RDCU_DEV *dev)
{
    recordsAsked++;
    return ((PHCD_USB_DEVICE)(PVOID)dev) - 1;
}

/* RdcuDevInfo as the adapter answers it inside the presentation upcall:
 * infoStatus, and the generation infoGen; the handle asked recorded. */
RDCU_STATUS RdcuDevInfo(RDCU_DEV *dev, RDCU_DEV_INFO *info)
{
    infosAsked++;
    infoHandle = dev;
    info->Generation = infoGen;
    return infoStatus;
}

ULONG HcdPdoPresent(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev, RDCU_DEV *handle,
                    ULONG generation)
{
    creates++;
    lastHc = hc;
    lastDev = dev;
    lastHandle = handle;
    lastGeneration = generation;
    return presentOutcome;
}

ULONG HcdPdoAbsent(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)
{
    gones++;
    lastHc = hc;
    lastDev = dev;
    return goneTicket;
}

/* As rdcu_hcd_pdo.c answers: 0 for serial 0, else whether the group is
 * still there (liveGroup, 0 when none is). */
ULONG HcdPdoGroupHeld(PHCD_CONTROLLER hc, ULONG serial)
{
    existsAsked++;
    lastHc = hc;
    askedSerial = serial;
    if (serial == 0) {
        return 0;
    }
    return serial == liveGroup ? 1UL : 0UL;
}

ULONG HcdPdoRefunction(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)
{
    represents++;
    lastHc = hc;
    lastDev = dev;
    return representCount;
}

VOID HcdPdoDormantAll(PHCD_CONTROLLER hc)
{
    dormants++;
    lastHc = hc;
}

static int resetBegins, resetRestores, resetEnds;
static RDCU_DEV *resetHandle;
static RDCU_STATUS resetAnswer, resetStatus;

VOID HcdCfgResetBegin(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                      RDCU_DEV *rdev)
{
    resetBegins++;
    lastHc = hc;
    lastDev = dev;
    resetHandle = rdev;
}

RDCU_STATUS HcdCfgResetRestore(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                               RDCU_DEV *rdev)
{
    resetRestores++;
    lastHc = hc;
    lastDev = dev;
    resetHandle = rdev;
    return resetAnswer;
}

VOID HcdCfgResetEnd(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                    RDCU_STATUS status)
{
    resetEnds++;
    lastHc = hc;
    lastDev = dev;
    resetStatus = status;
}

/* ------------------------------------------------------------------ */
/* The cases                                                           */
/* ------------------------------------------------------------------ */

static HCD_CONTROLLER hc1;
static HCD_CONTROLLER hc2;
static HCD_USB_DEVICE dev1;
static HCD_USB_DEVICE dev2;

#define HOST(hc) ((RDCU_HOST *)(hc))
/* A device's handle as the xHCI core gives it: its host part, laid out
 * right after the record (rdc-usb-core's record 0061, question 1267), so
 * the address one past the model's record; never read through. Each case
 * checks that the host function was given the record itself. */
#define DEV(d) ((RDCU_DEV *)(PVOID)((d) + 1))

static void caseWake(void)
{
    wakes = 0;
    raisedWakes = 0;
    lastHc = NULL;
    irqlNow = 0;
    RdcuSvcWakeWork(HOST(&hc1));
    check(wakes == 1 && lastHc == &hc1, "wake: the controller's thread woken");
    RdcuSvcWakeWork(HOST(&hc2));
    check(wakes == 2 && lastHc == &hc2, "wake: the other controller's");
    irqlNow = 2;
    RdcuSvcWakeWork(HOST(&hc1));
    check(wakes == 3 && raisedWakes == 0 && lastHc == &hc1,
          "wake: at DISPATCH_LEVEL the event set directly");
    irqlNow = 3;
    RdcuSvcWakeWork(HOST(&hc2));
    check(wakes == 3 && raisedWakes == 1 && lastHc == &hc2,
          "wake: above DISPATCH_LEVEL owed to the DPC, no event set");
    irqlNow = 28;
    RdcuSvcWakeWork(HOST(&hc1));
    check(wakes == 3 && raisedWakes == 2 && lastHc == &hc1,
          "wake: at an interrupt's IRQL owed to the DPC");
    irqlNow = 0;
}

static int zeroTo(ULONG bytes)
{
    ULONG i;

    for (i = 0; i < bytes; i++) {
        if (pool[i] != 0) {
            return 0;
        }
    }
    return pool[bytes] == (UCHAR)POOL_FILL;
}

static void caseMemory(void)
{
    void *p;
    RDCU_SIZE big;

    poolFail = 0;
    allocs = 0;
    p = RdcuSvcMemAlloc((RDCU_SIZE)16);
    check(p == (void *)pool && allocs == 1 && askedBytes == 16,
          "memory: 16 bytes asked of the pool");
    check(zeroTo(16), "memory: 16 bytes zeroed, the next one untouched");
    p = RdcuSvcMemAlloc((RDCU_SIZE)POOL_BYTES);
    check(p == (void *)pool && askedBytes == POOL_BYTES && zeroTo(POOL_BYTES),
          "memory: a whole block zeroed");
    p = RdcuSvcMemAlloc((RDCU_SIZE)1);
    check(p == (void *)pool && askedBytes == 1 && zeroTo(1),
          "memory: one byte");
    p = RdcuSvcMemAlloc((RDCU_SIZE)0);
    check(p == (void *)pool && askedBytes == 0 && zeroTo(0),
          "memory: none asked, the pool's answer");
    poolFail = 1;
    p = RdcuSvcMemAlloc((RDCU_SIZE)8);
    check(p == RDCU_NULL && askedBytes == 8, "memory: the pool's failure");
    poolFail = 0;

    /* The largest count the pool carries goes to it whole. */
    allocs = 0;
    p = RdcuSvcMemAlloc((RDCU_SIZE)0xFFFFFFFFUL);
    check(allocs == 1 && askedBytes == 0xFFFFFFFFUL && p == RDCU_NULL,
          "memory: 0xFFFFFFFF bytes asked as they are");
    if (sizeof(RDCU_SIZE) > 4) {
        /* 2^32 + 16: the pool would be asked for 16 if it were cut. */
        big = (RDCU_SIZE)0xFFFFFFFFUL;
        big += 17;
        allocs = 0;
        p = RdcuSvcMemAlloc(big);
        check(p == RDCU_NULL && allocs == 0,
              "memory: past 32 bits refused, the pool not asked");
        big = (RDCU_SIZE)0xFFFFFFFFUL;
        big += 1;
        p = RdcuSvcMemAlloc(big);
        check(p == RDCU_NULL && allocs == 0,
              "memory: 2^32 refused, the pool not asked");
    }

    frees = 0;
    RdcuSvcMemFree(pool);
    check(frees == 1 && freed == (PVOID)pool, "memory: the block given back");
    RdcuSvcMemFree(RDCU_NULL);
    check(frees == 2 && freed == NULL, "memory: RDCU_NULL passed to the pool");
}

static void caseSerial(void)
{
    RDCU_BOOL unique;

    holds = 0;
    unholds = 0;
    lockFaults = 0;
    irqlNow = 0;
    uniqueAnswer = 1;
    unique = RdcuSvcSerialHold(HOST(&hc1), DEV(&dev1));
    check(unique == RDCU_TRUE, "serial: unique");
    check(holds == 1 && lastDev == &dev1, "serial: the device asked after");
    check(lockHeld && irqlNow == 2, "serial: the lock held after the hold");
    RdcuSvcSerialUnhold(HOST(&hc1));
    check(unholds == 1 && !lockHeld, "serial: the unhold releases it");
    check(unholdIrql == 0 && irqlNow == 0,
          "serial: back to PASSIVE_LEVEL, the IRQL the acquire found");

    /* From APC_LEVEL (1), another device, a twin found. */
    irqlNow = 1;
    uniqueAnswer = 0;
    unique = RdcuSvcSerialHold(HOST(&hc2), DEV(&dev2));
    check(unique == RDCU_FALSE, "serial: a twin is not unique");
    check(lastDev == &dev2 && lockHeld, "serial: held for a twin too");
    RdcuSvcSerialUnhold(HOST(&hc2));
    check(unholdIrql == 1 && irqlNow == 1 && !lockHeld,
          "serial: back to APC_LEVEL");

    /* Any non-zero answer of the host's is unique. */
    irqlNow = 0;
    uniqueAnswer = 7;
    unique = RdcuSvcSerialHold(HOST(&hc1), DEV(&dev1));
    check(unique == RDCU_TRUE, "serial: a non-zero answer is unique");
    RdcuSvcSerialUnhold(HOST(&hc1));
    check(irqlNow == 0, "serial: back again");

    /* From DISPATCH_LEVEL, then PASSIVE_LEVEL: each unhold the IRQL of its
     * own hold. */
    irqlNow = 2;
    (void)RdcuSvcSerialHold(HOST(&hc1), DEV(&dev1));
    RdcuSvcSerialUnhold(HOST(&hc1));
    check(unholdIrql == 2, "serial: from DISPATCH_LEVEL, back to it");
    irqlNow = 0;
    (void)RdcuSvcSerialHold(HOST(&hc1), DEV(&dev1));
    RdcuSvcSerialUnhold(HOST(&hc1));
    check(unholdIrql == 0, "serial: the next hold's own IRQL");

    check(holds == unholds && holds == 5, "serial: every hold balanced");
    check(lockFaults == 0, "serial: never taken twice or released unheld");
}

/* Design record 0060, step W5: the presentation's outcome and the
 * generation, read from RdcuDevInfo inside the upcall, handed down with the
 * handle; nothing presented when the device is gone or has no generation. */
static void casePresent(void)
{
    RDCU_STATUS s;

    creates = 0;
    infosAsked = 0;
    infoStatus = RDCU_OK;
    infoGen = 7;
    presentOutcome = HCD_PRESENT_MADE;
    s = RdcuSvcDevPresent(HOST(&hc1), DEV(&dev1));
    check(s == RDCU_OK && creates == 1 && lastHc == &hc1 && lastDev == &dev1,
          "present: made is RDCU_OK, the device's PDOs made");
    check(lastHandle == DEV(&dev1) && lastGeneration == 7 &&
              infosAsked == 1 && infoHandle == DEV(&dev1),
          "present: the handle and its generation handed down");
    infoGen = 0x80000001UL;
    s = RdcuSvcDevPresent(HOST(&hc2), DEV(&dev2));
    check(s == RDCU_OK && lastHc == &hc2 && lastDev == &dev2 &&
              lastHandle == DEV(&dev2) && lastGeneration == 0x80000001UL,
          "present: another device, its own generation");

    /* The deferred success: a success, not RDCU_OK, never negative. */
    infoGen = 8;
    presentOutcome = HCD_PRESENT_DEFERRED;
    s = RdcuSvcDevPresent(HOST(&hc1), DEV(&dev1));
    check(s == RDCU_PRESENT_DEFERRED && s > 0,
          "present: sent back to USB 2.0 is the deferred success");
    check(creates == 3 && lastGeneration == 8,
          "present: the deferred one asked the host once");

    presentOutcome = HCD_PRESENT_FAILED;
    s = RdcuSvcDevPresent(HOST(&hc1), DEV(&dev1));
    check(s == RDCU_E_FAILED && s < 0,
          "present: a failure is negative, as the interim one");
    presentOutcome = 99;
    s = RdcuSvcDevPresent(HOST(&hc1), DEV(&dev1));
    check(s == RDCU_E_FAILED, "present: an outcome not listed is a failure");
    check(creates == 5, "present: one creation each");

    /* No information, or generation 0: nothing asked of the host. */
    presentOutcome = HCD_PRESENT_MADE;
    infoStatus = RDCU_E_GONE;
    s = RdcuSvcDevPresent(HOST(&hc1), DEV(&dev1));
    check(s == RDCU_E_FAILED && creates == 5,
          "present: a device already absent is not presented");
    infoStatus = RDCU_OK;
    infoGen = 0;
    s = RdcuSvcDevPresent(HOST(&hc1), DEV(&dev1));
    check(s == RDCU_E_FAILED && creates == 5,
          "present: generation 0 is not presented");
    check(infosAsked == 7, "present: the information asked every time");
    infoGen = 1;
}

static void caseAbsent(void)
{
    RDCU_U32 ticket;

    gones = 0;
    goneTicket = 0;
    ticket = RdcuSvcDevAbsent(HOST(&hc1), DEV(&dev1));
    check(ticket == 0 && gones == 1 && lastHc == &hc1 && lastDev == &dev1,
          "absent: nothing to wait for is ticket 0");
    goneTicket = 0x1234UL;
    ticket = RdcuSvcDevAbsent(HOST(&hc2), DEV(&dev2));
    check(ticket == 0x1234UL && lastHc == &hc2 && lastDev == &dev2,
          "absent: the group's serial is the ticket");
}

/* RdcuSvcDevAbsentDone against HcdPdoGroupHeld for the same ticket,
 * each polarity (record 0050, section 7). */
static void caseAbsentDone(void)
{
    RDCU_U32 ticket;
    RDCU_BOOL done;

    goneTicket = 41;
    ticket = RdcuSvcDevAbsent(HOST(&hc1), DEV(&dev1));
    liveGroup = 41;
    existsAsked = 0;
    done = RdcuSvcDevAbsentDone(HOST(&hc1), ticket);
    check(existsAsked == 1 && askedSerial == 41 && lastHc == &hc1,
          "absent done: the same ticket asked after");
    check(HcdPdoGroupHeld(&hc1, 41) != 0 && done == RDCU_FALSE,
          "absent done: the group still there is not done");
    liveGroup = 0;
    done = RdcuSvcDevAbsentDone(HOST(&hc1), ticket);
    check(HcdPdoGroupHeld(&hc1, 41) == 0 && done == RDCU_TRUE,
          "absent done: the group gone is done");
    liveGroup = 42;
    done = RdcuSvcDevAbsentDone(HOST(&hc2), ticket);
    check(done == RDCU_TRUE && lastHc == &hc2,
          "absent done: another group there does not hold this ticket");
    done = RdcuSvcDevAbsentDone(HOST(&hc2), 42);
    check(done == RDCU_FALSE, "absent done: that group's own ticket is not done");
    done = RdcuSvcDevAbsentDone(HOST(&hc1), 0);
    check(done == RDCU_TRUE && askedSerial == 0,
          "absent done: ticket 0 is done");
    liveGroup = 0;
}

static void caseRefunction(void)
{
    RDCU_STATUS s;

    represents = 0;
    representCount = 0;
    s = RdcuSvcDevRefunction(HOST(&hc1), DEV(&dev1));
    check(s == RDCU_OK && represents == 1 && lastHc == &hc1 && lastDev == &dev1,
          "refunction: none made is RDCU_OK");
    representCount = 3;
    s = RdcuSvcDevRefunction(HOST(&hc2), DEV(&dev2));
    check(s == RDCU_OK && represents == 2 && lastHc == &hc2 && lastDev == &dev2,
          "refunction: three made is RDCU_OK");
}

static void caseDormant(void)
{
    dormants = 0;
    RdcuSvcDevDormantAll(HOST(&hc2));
    check(dormants == 1 && lastHc == &hc2, "dormant: the controller's devices");
}

/* The port reset's three upcalls (design record 0060, section 17.3): each
 * the cfg unit's body once, with the controller, the device's record and
 * its handle, Restore's answer and End's status passed through. */
static void caseReset(void)
{
    RDCU_STATUS s;
    int before;

    before = calls();
    resetBegins = resetRestores = resetEnds = 0;
    lastHc = NULL;
    lastDev = NULL;
    resetHandle = RDCU_NULL;
    RdcuSvcDevResetBegin(HOST(&hc1), DEV(&dev1));
    check(resetBegins == 1 && lastHc == &hc1 && lastDev == &dev1 &&
              resetHandle == DEV(&dev1),
          "reset: Begin's body with the controller, the record and the handle");
    resetAnswer = RDCU_E_IO;
    s = RdcuSvcDevResetRestore(HOST(&hc2), DEV(&dev1));
    check(resetRestores == 1 && lastHc == &hc2 && lastDev == &dev1 &&
              resetHandle == DEV(&dev1),
          "reset: Restore's body with the controller, the record and the handle");
    check(s == RDCU_E_IO, "reset: Restore's answer passed through");
    resetAnswer = RDCU_OK;
    check(RdcuSvcDevResetRestore(HOST(&hc1), DEV(&dev1)) == RDCU_OK,
          "reset: Restore's RDCU_OK passed through");
    RdcuSvcDevResetEnd(HOST(&hc1), DEV(&dev1), RDCU_E_GONE);
    check(resetEnds == 1 && lastHc == &hc1 && lastDev == &dev1 &&
              resetStatus == RDCU_E_GONE,
          "reset: End's body with the controller, the record and the status");
    check(resetBegins == 1 && resetRestores == 2,
          "reset: each upcall its own body only");
    check(calls() == before, "reset: no other host function called");
}

/* ---- The release's hold (rdc-usb-core's record 0065, section 14) ---- */

static int gateCloses;
static int gateOpens;
static int gateOrder;           /* 1 closed, 2 opened after, -1 out of order */
static PHCD_CONTROLLER gateHc;
static PHCD_USB_DEVICE gateDev;

VOID HcdIoGateClose(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)
{
    gateCloses++;
    gateHc = hc;
    gateDev = dev;
    gateOrder = (gateOrder == 0) ? 1 : -1;
}

VOID HcdIoGateOpen(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)
{
    gateOpens++;
    if (hc != gateHc || dev != gateDev) {
        gateOrder = -1;
    }
    gateOrder = (gateOrder == 1) ? 2 : -1;
}

/* Enter closes the named device's gate and nothing else; Leave opens the
 * same gate after it; no other host function is reached. */
static void caseReleaseHold(void)
{
    int before;

    before = calls();
    gateCloses = gateOpens = gateOrder = 0;
    HcdCfgReleaseEnter(&hc2, &dev2);
    check(gateCloses == 1 && gateOpens == 0 && gateHc == &hc2 && gateDev == &dev2,
          "release hold: Enter closes the device's gate, opens nothing");
    HcdCfgReleaseLeave(&hc2, &dev2);
    check(gateCloses == 1 && gateOpens == 1 && gateOrder == 2,
          "release hold: Leave opens the same gate, after the close");
    check(calls() == before, "release hold: no other host function called");
}


/* ---- The controller's DMA blocks ------------------------------------ */

static void dmaReset(void)
{
    int i;

    for (i = 0; i < DMA_SCRIPT; i++) {
        dmaScript[i] = 0;
        dmaAskedBytes[i] = 0;
    }
    dmaNext = 0;
    dmaAllocs = 0;
    dmaFrees = 0;
    dmaFreedBytes = 0;
    dmaFreedPa = 0;
    dmaFreedVa = NULL;
    dmaKeeps = 0;
    dmaKeptBytes = 0;
    dmaHc = NULL;
    recBase = recNext;
    recFrees = 0;
    poolFail = 0;
}

static int dmaZero(const UCHAR *p, ULONG bytes)
{
    ULONG i;

    for (i = 0; i < bytes; i++) {
        if (p[i] != 0) {
            return 0;
        }
    }
    return 1;
}

/* The blocks in a controller's register: each record's first member is
 * its link (HCD_DMA_BLOCK.Next, rdcu_hcd_csvc.c). */
static int registerCount(PHCD_CONTROLLER hc)
{
    int n = 0;
    struct _HCD_DMA_BLOCK *b;

    for (b = hc->DmaBlocks; b != NULL && n <= RECS; b = *(struct _HCD_DMA_BLOCK **)b) {
        n++;
    }
    return n;
}

static ULONG dmaPuts, eventRingCloses, ledgerQuits;

static VOID putDmaAdapter(TEST_DMA_ADAPTER *adapter)
{
    check(adapter == hc1.Dma, "dma: returned the active adapter");
    check(dmaAllocs == dmaFrees, "dma: returned adapter after freeing its buffers");
    dmaPuts++;
}

static VOID hcdDmaEventRingClose(PHCD_CONTROLLER hc)
{
    check(hc->Dma != NULL && registerCount(hc) == 0,
          "dma: closed event ring after settling the register and before the adapter");
    eventRingCloses++;
}

static VOID hcdLedgerQuit(VOID)
{
    ledgerQuits++;
}

#include "xhci_dma_close.h"

static void caseDma(void)
{
    RDCU_DEVADDR at;
    UCHAR *p;
    UCHAR *q;
    RDCU_SIZE big;
    static const TEST_DMA_OPERATIONS operations = { putDmaAdapter };
    TEST_DMA_ADAPTER adapter = { &operations };

    dmaRecs = 1;
    hc1.DmaBlocks = NULL;
    hc2.DmaBlocks = NULL;
    hc1.DmaBlocksLock = 0;
    hc2.DmaBlocksLock = 0;

    /* A block that meets its alignment and boundary as the adapter gives
     * it: one common buffer of its size, its address handed out, zeroed. */
    dmaReset();
    dmaScript[0] = 0x00110000UL;
    p = (UCHAR *)RdcuSvcDmaAlloc(HOST(&hc1), (RDCU_SIZE)0x10000UL, (RDCU_SIZE)0x1000UL,
                                 (RDCU_SIZE)0x80000000UL, &at);
    check(p == &dmaMem[0x10000] && at == 0x00110000UL && dmaHc == &hc1,
          "dma: a block as the adapter gives it, its device address");
    check(dmaAllocs == 1 && dmaAskedBytes[0] == 0x10000UL && recNext - recBase == 1,
          "dma: one buffer of its size and one record");
    check(p != NULL && dmaZero(p, 0x10000UL), "dma: the block zeroed");
    check(registerCount(&hc1) == 1 && registerCount(&hc2) == 0, "dma: in its controller's register");
    RdcuSvcDmaFree(HOST(&hc1), p, (RDCU_SIZE)0x10000UL);
    check(dmaFrees == 1 && dmaFreedBytes == 0x10000UL && dmaFreedPa == 0x00110000UL &&
          dmaFreedVa == (PVOID)p && recFrees == 1,
          "dma: freed with its device address and size, its record with it");
    check(registerCount(&hc1) == 0, "dma: out of the register");
    RdcuSvcDmaFree(HOST(&hc1), p, (RDCU_SIZE)0x10000UL);
    check(dmaFrees == 1 && recFrees == 1, "dma: a second free of it does nothing");
    RdcuSvcDmaFree(HOST(&hc1), RDCU_NULL, (RDCU_SIZE)0);
    check(dmaFrees == 1, "dma: RDCU_NULL passed over");

    /* One that would cross its boundary: given back, twice its size asked,
     * the block moved to the next boundary inside it. */
    dmaReset();
    dmaScript[0] = 0x00113000UL;
    dmaScript[1] = 0x00122000UL;
    p = (UCHAR *)RdcuSvcDmaAlloc(HOST(&hc1), (RDCU_SIZE)0x3000UL, (RDCU_SIZE)0x1000UL,
                                 (RDCU_SIZE)0x4000UL, &at);
    check(dmaAllocs == 2 && dmaAskedBytes[0] == 0x3000UL && dmaAskedBytes[1] == 0x6000UL,
          "dma: crossing, its size then twice it asked");
    check(dmaFrees == 1 && dmaFreedPa == 0x00113000UL && dmaFreedBytes == 0x3000UL,
          "dma: crossing, the first buffer given back");
    check(at == 0x00124000UL && p == &dmaMem[0x24000], "dma: crossing, moved to the next boundary");
    check(p != NULL && dmaZero(p, 0x3000UL) && dmaMem[0x22000] == (UCHAR)DMA_FILL,
          "dma: crossing, the block zeroed and the room before it not");
    RdcuSvcDmaFree(HOST(&hc1), p, (RDCU_SIZE)0x3000UL);
    check(dmaFrees == 2 && dmaFreedPa == 0x00122000UL && dmaFreedBytes == 0x6000UL &&
          dmaFreedVa == (PVOID)&dmaMem[0x22000], "dma: crossing, the whole buffer freed");

    /* One the adapter does not align: twice its size and its alignment's
     * room, the block the aligned start inside. */
    dmaReset();
    dmaScript[0] = 0x00131000UL;
    dmaScript[1] = 0x00141000UL;
    p = (UCHAR *)RdcuSvcDmaAlloc(HOST(&hc1), (RDCU_SIZE)0x10000UL, (RDCU_SIZE)0x10000UL,
                                 (RDCU_SIZE)0x10000UL, &at);
    check(dmaAskedBytes[1] == 0x30000UL && at == 0x00150000UL && p == &dmaMem[0x50000],
          "dma: unaligned, the aligned start of a larger buffer");
    RdcuSvcDmaFree(HOST(&hc1), p, (RDCU_SIZE)0x10000UL);
    check(dmaFreedPa == 0x00141000UL && dmaFreedBytes == 0x30000UL, "dma: unaligned, freed whole");

    /* The contract's rules broken: nothing asked of the adapter or the
     * pool. */
    dmaReset();
    check(RdcuSvcDmaAlloc(HOST(&hc1), (RDCU_SIZE)0, (RDCU_SIZE)0x1000UL, (RDCU_SIZE)0x10000UL, &at) == RDCU_NULL &&
          RdcuSvcDmaAlloc(HOST(&hc1), (RDCU_SIZE)0x1000UL, (RDCU_SIZE)3, (RDCU_SIZE)0x10000UL, &at) == RDCU_NULL &&
          RdcuSvcDmaAlloc(HOST(&hc1), (RDCU_SIZE)0x800UL, (RDCU_SIZE)16, (RDCU_SIZE)0x800UL, &at) == RDCU_NULL &&
          RdcuSvcDmaAlloc(HOST(&hc1), (RDCU_SIZE)0x1000UL, (RDCU_SIZE)16, (RDCU_SIZE)0x3000UL, &at) == RDCU_NULL &&
          RdcuSvcDmaAlloc(HOST(&hc1), (RDCU_SIZE)0x20000UL, (RDCU_SIZE)16, (RDCU_SIZE)0x10000UL, &at) == RDCU_NULL,
          "dma: a size of 0, an alignment of 3, a boundary under a page or not a power of two, a size past the boundary refused");
    check(dmaAllocs == 0 && recNext - recBase == 0 && at == 0, "dma: refused, nothing asked, no address");
    big = ((RDCU_SIZE)1 << 16) << 16;
    if (sizeof(RDCU_SIZE) > 4) {
        big = big + (RDCU_SIZE)0x1000UL;
        check(RdcuSvcDmaAlloc(HOST(&hc1), big, (RDCU_SIZE)0x1000UL, big << 1, &at) == RDCU_NULL &&
              dmaAllocs == 0, "dma: a size past 32 bits refused (amd64)");
    }

    /* The adapter's or the pool's refusal. */
    dmaReset();
    check(RdcuSvcDmaAlloc(HOST(&hc1), (RDCU_SIZE)0x1000UL, (RDCU_SIZE)0x1000UL, (RDCU_SIZE)0x80000000UL, &at) == RDCU_NULL &&
          dmaAllocs == 1 && recNext - recBase == 1 && recFrees == 1 && registerCount(&hc1) == 0,
          "dma: the adapter's refusal, the record given back");
    dmaReset();
    poolFail = 1;
    dmaScript[0] = 0x00110000UL;
    check(RdcuSvcDmaAlloc(HOST(&hc1), (RDCU_SIZE)0x1000UL, (RDCU_SIZE)0x1000UL, (RDCU_SIZE)0x80000000UL, &at) == RDCU_NULL &&
          dmaAllocs == 0, "dma: no record, no buffer asked");
    poolFail = 0;
    dmaReset();
    dmaScript[0] = 0x00113000UL;
    check(RdcuSvcDmaAlloc(HOST(&hc1), (RDCU_SIZE)0x3000UL, (RDCU_SIZE)0x1000UL, (RDCU_SIZE)0x4000UL, &at) == RDCU_NULL &&
          dmaAllocs == 2 && dmaFrees == 1 && recFrees == 1,
          "dma: crossing and the larger buffer refused, nothing held");

    dmaReset();
    hc1.Dma = &adapter;
    HcdDmaAdapterClose(&hc1);
    check(hc1.Dma == NULL && dmaPuts == 1 && eventRingCloses == 1 && ledgerQuits == 1,
          "dma: a clean close returns the adapter and leaves the ledger");

    /* The release: every block left charged kept once, the register
     * emptied, a later free of one of them doing nothing; each controller
     * its own register. */
    dmaReset();
    dmaScript[0] = 0x00110000UL;
    dmaScript[1] = 0x00130000UL;
    dmaScript[2] = 0x00160000UL;
    p = (UCHAR *)RdcuSvcDmaAlloc(HOST(&hc1), (RDCU_SIZE)0x10000UL, (RDCU_SIZE)0x1000UL, (RDCU_SIZE)0x80000000UL, &at);
    q = (UCHAR *)RdcuSvcDmaAlloc(HOST(&hc1), (RDCU_SIZE)0x2000UL, (RDCU_SIZE)0x1000UL, (RDCU_SIZE)0x80000000UL, &at);
    (void)RdcuSvcDmaAlloc(HOST(&hc2), (RDCU_SIZE)0x1000UL, (RDCU_SIZE)0x1000UL, (RDCU_SIZE)0x80000000UL, &at);
    check(registerCount(&hc1) == 2 && registerCount(&hc2) == 1, "dma: two registers");
    RdcuSvcDmaFree(HOST(&hc2), p, (RDCU_SIZE)0x10000UL);
    check(dmaFrees == 0 && registerCount(&hc1) == 2, "dma: another controller's block not freed by this one");
    hc1.Dma = &adapter;
    HcdDmaAdapterClose(&hc1);
    check(hc1.Dma == NULL && dmaPuts == 1 && eventRingCloses == 2 && ledgerQuits == 1,
          "dma: a pinned bounce keeps its adapter and ledger even without the core keep flag");
    check(dmaKeeps == 2 && dmaKeptBytes == 0x12000UL && dmaHc == &hc1 && recFrees == 2,
          "dma: the release, each block left charged kept once");
    check(registerCount(&hc1) == 0 && registerCount(&hc2) == 1, "dma: the register emptied, the other's kept");
    RdcuSvcDmaFree(HOST(&hc1), q, (RDCU_SIZE)0x2000UL);
    check(dmaFrees == 0, "dma: a kept block's later free does nothing");
    HcdDmaAdapterClose(&hc1);
    check(dmaKeeps == 2 && dmaPuts == 1 && eventRingCloses == 2,
          "dma: a second release keeps nothing more and never returns the adapter");
    HcdDmaBlocksRelease(&hc2);
    check(dmaKeeps == 3 && registerCount(&hc2) == 0, "dma: the other controller's at its release");

    check(dmaLockFaults == 0 && dmaLockHeld == 0,
          "dma: the register's lock in pairs, never held across a call down");
    dmaRecs = 0;
}

static ULONG idleUrbs;
static PHCD_CONTROLLER idleHc;
static PHCD_USB_DEVICE idleDev;
/* IRQL: <= DISPATCH_LEVEL; controller lock held, no lock taken. */
ULONG HcdIoUrbsIdle(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)
{
    idleHc = hc;
    idleDev = dev;
    return idleUrbs;
}
/* IRQL: <= DISPATCH_LEVEL; models the controller lock held. */
static void caseRequestsIdle(void)
{
    ULONG u;
    for (u = 0; u <= 1; u++) {
        idleUrbs = u;
        check(RdcuSvcDevRequestsIdle(HOST(&hc1), DEV(&dev1)) ==
              (u ? RDCU_TRUE : RDCU_FALSE), "idle: host transfer fact");
        check(idleHc == &hc1 && idleDev == &dev1, "idle: translated handle");
    }
}
/* Models work with the controller lock for Read and Commit and the
 * unlocked hand-off for Publish. No client facts cross the first seam. */
int main(void)
{
    RdcuHostNoDialogs();
    {
    hc1.Id = 1;
    hc2.Id = 2;
    dev1.Id = 1;
    dev2.Id = 2;
    caseRequestsIdle();
    caseWake();
    caseMemory();
    caseSerial();
    casePresent();
    caseAbsent();
    caseAbsentDone();
    caseRefunction();
    caseDormant();
    caseReset();
    caseReleaseHold();
    caseDma();
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
