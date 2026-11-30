/*
 * cm_call.c - the pure half of the per-member call workers (cm_call.h;
 * roadmap-usb4.md task 42-A.12): interface 3's R6f handoff word over one
 * CM_CALL slot. The driver (cm_callwk.c) calls each function under the
 * slot's block lock, except CmCallInit, before the worker thread is made
 * (its comment); test\test_cm_call.c runs them on the host.
 *
 * DDK-free: part of the pure core. C89, no 64-bit arithmetic. IRQL: any.
 */

#include "../xhci_compat.h"
#include "rdcu_cm_call.h"

/* IRQL: any; pure, no lock. Called by CmCallSubmit and CmCallTake, under the
 * block's lock. */
static VOID cmCallCopy(PUCHAR to, const UCHAR *from, ULONG bytes)
{
    ULONG k;

    for (k = 0; k < bytes; k++) {
        to[k] = from[k];
    }
}

/* IRQL: any; pure, no lock. Called by CmCallInit, CmCallClaim, CmCallStopSlot
 * and CmCallSubmit. */
static VOID cmCallZero(PUCHAR to, ULONG bytes)
{
    ULONG k;

    for (k = 0; k < bytes; k++) {
        to[k] = 0;
    }
}

/* IRQL: any; pure, no lock of its own. Its one caller, CmCallwkStart
 * (rdcu_cm_callwk.c), calls it before the slot's worker thread is made, with
 * the block's lock not held. */
VOID CmCallInit(PCM_CALL c)
{
    cmCallZero((PUCHAR)c, (ULONG)sizeof(*c));
    c->State = CM_CALL_IDLE;
}

/* IRQL: any; pure, no lock of its own. Its one caller, CmCallwkSubmit
 * (rdcu_cm_callwk.c), holds the block's spin lock, so DISPATCH_LEVEL there. */
ULONG CmCallSubmit(PCM_CALL c, ULONG kind, CM_CALL_RUN run, PVOID context,
                   const VOID *op, ULONG bytes, ULONG nowMs)
{
    if (c->State != CM_CALL_IDLE || run == NULL ||
        bytes > CM_CALL_OP_BYTES || (bytes != 0 && op == NULL)) {
        return 0;
    }
    c->NextId = c->NextId + 1;
    if (c->NextId == 0) {
        c->NextId = 1;
    }
    cmCallZero((PUCHAR)c->Op, CM_CALL_OP_BYTES);
    if (bytes != 0) {
        cmCallCopy((PUCHAR)c->Op, (const UCHAR *)op, bytes);
    }
    c->OpBytes = bytes;
    c->Run = run;
    c->Late = NULL;
    c->Withdrawn = 0;
    c->Context = context;
    c->Kind = kind;
    c->SubmittedAt = nowMs;
    c->Id = c->NextId;
    c->Ran = 0;
    c->ResBytes = 0;
    /* The word last: a worker that sees SUBMITTED sees the rest. */
    *(volatile ULONG *)&c->State = CM_CALL_SUBMITTED;
    return c->Id;
}

/* IRQL: any; pure, no lock of its own. Its one caller, CmCallwkSubmit, holds
 * the block's spin lock. */
VOID CmCallSetLate(PCM_CALL c, CM_CALL_LATE late)
{
    c->Late = late;
}

/* IRQL: any; pure, no lock of its own. Its one caller, CmCallwkStop
 * (rdcu_cm_callwk.c), holds the block's spin lock. */
BOOLEAN CmCallStopSlot(PCM_CALL c)
{
    if (c->State != CM_CALL_SUBMITTED || (c->Kind & CM_CALL_K_DETACH) != 0) {
        return FALSE;
    }
    cmCallZero((PUCHAR)c->Res, CM_CALL_RES_BYTES);
    c->ResBytes = 0;
    c->Withdrawn = 1;
    c->Ran = c->Id;
    *(volatile ULONG *)&c->State = CM_CALL_DONE;
    return TRUE;
}

/* IRQL: any; pure, no lock of its own, reads the slot. Its one caller,
 * cmCwThread (rdcu_cm_callwk.c), holds the block's spin lock. */
BOOLEAN CmCallLateDue(const CM_CALL *c, PULONG outcome)
{
    if (c->State != CM_CALL_DONE) {
        return FALSE;
    }
    *outcome = c->Withdrawn ? CM_CALL_L_WITHDRAWN : CM_CALL_L_RESULT;
    return TRUE;
}

/* IRQL: any; pure, no lock of its own, reads the slot. Its one caller,
 * cmCwThread, holds the block's spin lock. */
BOOLEAN CmCallRunsAfterStop(const CM_CALL *c)
{
    return (BOOLEAN)(c->State == CM_CALL_SUBMITTED &&
                     (c->Kind & CM_CALL_K_DETACH) != 0);
}

/* IRQL: any; pure, no lock of its own. Its one caller, cmCwThread, holds the
 * block's spin lock, which is what makes the claim exclusive (rdcu_cm_call.h). */
BOOLEAN CmCallClaim(PCM_CALL c)
{
    if (c->State != CM_CALL_SUBMITTED) {
        return FALSE;
    }
    cmCallZero((PUCHAR)c->Res, CM_CALL_RES_BYTES);
    c->ResBytes = 0;
    *(volatile ULONG *)&c->State = CM_CALL_RUNNING;
    return TRUE;
}

/* IRQL: any; pure, no lock of its own. Its one caller, cmCwThread, holds the
 * block's spin lock. */
VOID CmCallFinish(PCM_CALL c, ULONG resBytes)
{
    if (c->State != CM_CALL_RUNNING) {
        return;
    }
    c->ResBytes = resBytes > CM_CALL_RES_BYTES ? CM_CALL_RES_BYTES
                                               : resBytes;
    c->Ran = c->Id;
    *(volatile ULONG *)&c->State = CM_CALL_DONE;
}

/* IRQL: any; pure, no lock of its own. Its callers, CmCallwkTake and
 * cmCwHandOver (rdcu_cm_callwk.c), hold the block's spin lock. */
ULONG CmCallTake(PCM_CALL c, ULONG id, VOID *res, ULONG bytes, PULONG got)
{
    ULONG n;

    if (got != NULL) {
        *got = 0;
    }
    if (c->State == CM_CALL_IDLE) {
        return CM_CALL_T_NONE;
    }
    if (c->State != CM_CALL_DONE) {
        return CM_CALL_T_BUSY;
    }
    if (id == 0 || c->Ran != id) {
        /* A result the thread did not ask for (a stale id): dropped. */
        *(volatile ULONG *)&c->State = CM_CALL_IDLE;
        return CM_CALL_T_STALE;
    }
    n = c->ResBytes < bytes ? c->ResBytes : bytes;
    if (res != NULL && n != 0) {
        cmCallCopy((PUCHAR)res, (const UCHAR *)c->Res, n);
    }
    if (got != NULL) {
        *got = n;
    }
    *(volatile ULONG *)&c->State = CM_CALL_IDLE;
    return CM_CALL_T_TAKEN;
}

/* IRQL: any; pure, no lock of its own. No caller in the driver; test_cm_call
 * calls it on the host. A caller in the driver would hold the block's lock,
 * as for the others (rdcu_cm_call.h). */
BOOLEAN CmCallWithdraw(PCM_CALL c, ULONG id)
{
    if (c->State != CM_CALL_SUBMITTED || c->Id != id || id == 0) {
        return FALSE;
    }
    *(volatile ULONG *)&c->State = CM_CALL_IDLE;
    return TRUE;
}

/* IRQL: any; pure, no lock of its own, reads the slot. No caller in the
 * driver; test_cm_call calls it on the host. */
ULONG CmCallAge(const CM_CALL *c, ULONG nowMs)
{
    if (c->State == CM_CALL_IDLE) {
        return 0;
    }
    return nowMs - c->SubmittedAt;
}
