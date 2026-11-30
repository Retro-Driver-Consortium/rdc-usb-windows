/*
 * rdcu_msg4.c - Windows mode-4 decision, resource decoder and record
 * serialization. Neutral helpers and judge are the core's xhci_msg4.c
 * and xhci_msg4.h (core record 0082, M1).
 */

#include "rdcu_msg4.h"
#include "xhci_poll.h"
#include "xhci.h"

/* ------------------------------------------------------------------ */
/* The decision                                                        */
/* ------------------------------------------------------------------ */


/* IRQL: any; pure, no lock. */
static ULONG xhciMsg4Value(ULONG read)
{
    return (read == XHCI_MSG4_NOT_FOUND) ? 0UL : read;
}

/* The seven ISA IRQs a claim can ever take (msi4nt record 05 section 2.2:
 * never 0, 1, 2, 8, 9 or 12 to 15).
 * IRQL: any; pure, no lock. */
static ULONG xhciMsg4IsaIrq(ULONG irq)
{
    return (irq == 3 || irq == 4 || irq == 5 || irq == 6 || irq == 7 ||
            irq == 10 || irq == 11) ? 1UL : 0UL;
}

/* IRQL: any; pure, no lock; writes only the caller's claim and reason. Its
 * one caller, hcdMsg4Decide (rdcu_hcd_ctl.c), runs at PASSIVE_LEVEL. */
ULONG XhciMsg4Decide(const XHCI_MSG4_IN *in, PXHCI_MSG4_CLAIM claim,
                     PULONG reason)
{
    XHCI_MSG4_CLAIM c;
    ULONG first;
    ULONG last;
    ULONG isa;
    ULONG high;

    c.Strategy = 0;
    c.Irq = 0;
    c.Pools = XHCI_MSG4_POOLS_ISA;
    c.LibPools = 1;
    c.HighFirst = 0;
    c.HighLast = 0;
    c.Budget = 0;
    if (claim != NULL) {
        *claim = c;
    }
    if (in->System != XHCI_MSG4_SYS_NT5) {
        *reason = XHCI_POLL_R_MSG4_NO_SYSTEM;
        return XHCI_POLL_DELIVERY_NONE;
    }
    if (in->Quarantined) {
        *reason = XHCI_POLL_R_MSG4_QUARANTINED;
        return XHCI_POLL_DELIVERY_NONE;
    }
    if (in->Avoided) {
        *reason = XHCI_POLL_R_MSG4_AVOIDED;
        return XHCI_POLL_DELIVERY_NONE;
    }

    c.Strategy = xhciMsg4Value(in->Strategy);
    if (c.Strategy != XHCI_MSG4_STRATEGY_CLAIM &&
        c.Strategy != XHCI_MSG4_STRATEGY_BORROW) {
        *reason = XHCI_POLL_R_MSG4_VALUE_INVALID;
        return XHCI_POLL_DELIVERY_NONE;
    }
    if (c.Strategy == XHCI_MSG4_STRATEGY_CLAIM) {
        c.Pools = in->PoolsOffered ? xhciMsg4Value(in->Pools)
                                   : XHCI_MSG4_POOLS_ISA;
        if (c.Pools != XHCI_MSG4_POOLS_ISA && c.Pools != XHCI_MSG4_POOLS_HIGH &&
            c.Pools != XHCI_MSG4_POOLS_BOTH) {
            *reason = XHCI_POLL_R_MSG4_VALUE_INVALID;
            return XHCI_POLL_DELIVERY_NONE;
        }
        isa = (c.Pools != XHCI_MSG4_POOLS_HIGH) ? 1UL : 0UL;
        high = (c.Pools != XHCI_MSG4_POOLS_ISA) ? 1UL : 0UL;
        c.LibPools = (isa ? 1UL : 0UL) | (high ? 2UL : 0UL);
        first = XHCI_MSG4_HIGH_FIRST;
        last = XHCI_MSG4_HIGH_LAST;
        if (high) {
            /* The range and the budget mean something only with the upper
             * pool: the library refuses either in a call without it, so
             * they are neither read nor passed otherwise. */
            c.HighFirst = xhciMsg4Value(in->InputFirst);
            c.HighLast = xhciMsg4Value(in->InputLast);
            c.Budget = xhciMsg4Value(in->Budget);
            if (c.HighFirst != 0 || c.HighLast != 0) {
                if (c.HighFirst < XHCI_MSG4_HIGH_FIRST ||
                    c.HighLast > XHCI_MSG4_HIGH_LAST ||
                    c.HighFirst > c.HighLast) {
                    *reason = XHCI_POLL_R_MSG4_VALUE_INVALID;
                    return XHCI_POLL_DELIVERY_NONE;
                }
                first = c.HighFirst;
                last = c.HighLast;
            }
            if (c.Budget > XHCI_MSG4_BUDGET_MAX) {
                *reason = XHCI_POLL_R_MSG4_VALUE_INVALID;
                return XHCI_POLL_DELIVERY_NONE;
            }
        }
        c.Irq = xhciMsg4Value(in->IsaIrq);
        if (c.Irq != 0 && !(isa && xhciMsg4IsaIrq(c.Irq)) &&
            !(high && c.Irq >= first && c.Irq <= last)) {
            *reason = XHCI_POLL_R_MSG4_VALUE_INVALID;
            return XHCI_POLL_DELIVERY_NONE;
        }
    } else if (!in->HaveInterrupt || in->Message ||
               (in->PinStatus == XHCI_POLL_PIN_READ && in->Pin == 0)) {
        *reason = XHCI_POLL_R_MSG4_NO_LINE;
        return XHCI_POLL_DELIVERY_NONE;
    }
    if (claim != NULL) {
        *claim = c;
    }
    *reason = XHCI_POLL_R_FORCED_MSG4;
    return XHCI_POLL_DELIVERY_MESSAGE;
}



/* ------------------------------------------------------------------ */
/* The veto's walk                                                     */
/* ------------------------------------------------------------------ */

/* IRQL: any; pure, no lock. */
static ULONG xhciMsg4Le32(const UCHAR *p)
{
    return (ULONG)p[0] | ((ULONG)p[1] << 8) | ((ULONG)p[2] << 16) |
           ((ULONG)p[3] << 24);
}

/* IRQL: any; no lock; reads the caller's value data and writes only its
 * count. Its caller, the resource-map query callback of rdcu_hcd_msgnt.c,
 * runs at PASSIVE_LEVEL. */
ULONG XhciMsg4ShareScan(const UCHAR *data, ULONG length, ULONG pdSize,
                        ULONG vector, PULONG interrupts)
{
    ULONG fulls;
    ULONG partials;
    ULONG off;
    ULONG f;
    ULONG p;
    ULONG extra;
    ULONG found;

    found = 0;
    if (data == NULL || (pdSize != 16 && pdSize != 20) ||
        length < XHCI_MSG4_RL_HEADER) {
        return XHCI_MSG4_SHARE_MALFORMED;
    }
    fulls = xhciMsg4Le32(data);
    if (fulls > XHCI_MSG4_MAX_FULL) {
        return XHCI_MSG4_SHARE_MALFORMED;
    }
    off = XHCI_MSG4_RL_HEADER;
    for (f = 0; f < fulls; f++) {
        if (length - off < XHCI_MSG4_FULL_HEADER) {
            return XHCI_MSG4_SHARE_MALFORMED;
        }
        partials = xhciMsg4Le32(data + off + XHCI_MSG4_FULL_COUNT);
        if (partials > XHCI_MSG4_MAX_PARTIAL) {
            return XHCI_MSG4_SHARE_MALFORMED;
        }
        off += XHCI_MSG4_FULL_HEADER;
        for (p = 0; p < partials; p++) {
            if (length - off < pdSize) {
                return XHCI_MSG4_SHARE_MALFORMED;
            }
            extra = 0;
            if (data[off + XHCI_MSG4_PD_TYPE] == XHCI_MSG4_TYPE_INTERRUPT) {
                if (interrupts != NULL) {
                    (*interrupts)++;
                }
                if (xhciMsg4Le32(data + off + XHCI_MSG4_PD_VECTOR) == vector) {
                    found = 1;
                }
            } else if (data[off + XHCI_MSG4_PD_TYPE] ==
                       XHCI_MSG4_TYPE_DEVSPECIFIC) {
                extra = xhciMsg4Le32(data + off + XHCI_MSG4_PD_DATASIZE);
            }
            off += pdSize;
            if (extra > length - off) {
                return XHCI_MSG4_SHARE_MALFORMED;
            }
            off += extra;
        }
    }
    return found ? XHCI_MSG4_SHARE_FOUND : XHCI_MSG4_SHARE_NONE;
}

static const char xhciMsg4Suffix[] = ".Translated";
#define XHCI_MSG4_SUFFIX_CHARS 11UL

/* IRQL: any; pure, no lock; its caller is that same query callback
 * (PASSIVE_LEVEL). */
ULONG XhciMsg4NameIsTranslated(const USHORT *name, ULONG chars)
{
    ULONG i;

    if (name == NULL || chars < XHCI_MSG4_SUFFIX_CHARS) {
        return 0;
    }
    name += chars - XHCI_MSG4_SUFFIX_CHARS;
    for (i = 0; i < XHCI_MSG4_SUFFIX_CHARS; i++) {
        if (name[i] != (USHORT)(UCHAR)xhciMsg4Suffix[i]) {
            return 0;
        }
    }
    return 1;
}

/* IRQL: any; pure, no lock; its caller is that same query callback
 * (PASSIVE_LEVEL). */
ULONG XhciMsg4NameIsOwn(const USHORT *name, ULONG chars, const USHORT *own,
                        ULONG ownChars)
{
    ULONG i;

    if (own == NULL || ownChars == 0 ||
        chars != ownChars + XHCI_MSG4_SUFFIX_CHARS ||
        !XhciMsg4NameIsTranslated(name, chars)) {
        return 0;
    }
    for (i = 0; i < ownChars; i++) {
        if (name[i] != own[i]) {
            return 0;
        }
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/* The refusal table                                                   */
/* ------------------------------------------------------------------ */





/* ------------------------------------------------------------------ */
/* The brake of strategy 1                                             */
/* ------------------------------------------------------------------ */


/* ------------------------------------------------------------------ */
/* The stranded-event judge                                            */
/* ------------------------------------------------------------------ */





/* ------------------------------------------------------------------ */
/* A refused claim's reasons                                           */
/* ------------------------------------------------------------------ */


/* ------------------------------------------------------------------ */
/* A refused start's record (section 4.5.20)                           */
/* ------------------------------------------------------------------ */

/* IRQL: any; pure, no lock. */
ULONG XhciMsg4IsStartRefusal(ULONG failed, ULONG delivery, ULONG reason)
{
    if (!failed || delivery != XHCI_POLL_DELIVERY_NONE) {
        return 0;
    }
    switch (reason) {
    case XHCI_POLL_R_MSG4_NO_SYSTEM:
    case XHCI_POLL_R_MSG4_NO_LINE:
    case XHCI_POLL_R_MSG4_AVOIDED:
    case XHCI_POLL_R_MSG4_SHARED:
    case XHCI_POLL_R_MSG4_REFUSED:
    case XHCI_POLL_R_MSG4_QUARANTINED:
    case XHCI_POLL_R_MSG4_VALUE_INVALID:
    case XHCI_POLL_R_MSG4_NO_INTERRUPT:
    case XHCI_POLL_R_MSG4_NO_IRQ:
    case XHCI_POLL_R_MSG4_CLAIM_REFUSED:
        return 1;
    default:
        return 0;
    }
}

/* IRQL: any; no lock; reads the caller's input and writes only its words.
 * Its one caller, the refused start's record in rdcu_hcd_msg4.c, runs at
 * PASSIVE_LEVEL. */
VOID XhciMsg4RecordBuild(const XHCI_M4REC_IN *in, PULONG words)
{
    ULONG i;

    for (i = 0; i < XHCI_M4REC_WORDS; i++) {
        words[i] = 0;
    }
    words[0] = XHCI_M4REC_MAGIC;
    words[1] = XHCI_M4REC_VERSION | (XHCI_M4REC_WORDS << 16);
    words[XHCI_M4REC_AT_STATE] =
        (in->State == XHCI_M4REC_REFUSED) ? XHCI_M4REC_REFUSED
                                          : XHCI_M4REC_CLEARED;
    words[3] = in->TimeLo;
    words[4] = in->TimeHi;
    words[6] = (in->System & 0xFFUL) | ((in->Flavour & 0xFFUL) << 8);
    words[7] = in->DriverVersion;
    if (in->State != XHCI_M4REC_REFUSED) {
        return;
    }
    words[5] = in->Status;
    words[8] = in->Location;
    for (i = 0; i < XHCI_M4REC_POLL_WORDS; i++) {
        words[XHCI_M4REC_AT_POLL + i] = (in->Poll != NULL) ? in->Poll[i] : 0;
    }
    words[XHCI_M4REC_AT_CONNECT] = in->ConnectStatus;
    for (i = 0; i < XHCI_M4REC_MSG4_WORDS; i++) {
        words[XHCI_M4REC_AT_MSG4 + i] = (in->Msg4 != NULL) ? in->Msg4[i] : 0;
    }
}

/* IRQL: any; pure, no lock. Its one caller, the refused start's record in
 * rdcu_hcd_msg4.c, runs at PASSIVE_LEVEL. */
ULONG XhciMsg4RecordState(ULONG present, ULONG binary, const UCHAR *data,
                          ULONG length)
{
    ULONG state;

    if (!present) {
        return XHCI_M4REC_ABSENT;
    }
    if (!binary || data == NULL || length < XHCI_M4REC_BYTES ||
        xhciMsg4Le32(data) != XHCI_M4REC_MAGIC ||
        (xhciMsg4Le32(data + 4) & 0xFFFFUL) != XHCI_M4REC_VERSION) {
        return XHCI_M4REC_FOREIGN;
    }
    state = xhciMsg4Le32(data + XHCI_M4REC_AT_STATE * 4);
    if (state == XHCI_M4REC_CLEARED) {
        return XHCI_M4REC_IS_CLEARED;
    }
    if (state == XHCI_M4REC_REFUSED) {
        return XHCI_M4REC_IS_REFUSED;
    }
    return XHCI_M4REC_FOREIGN;
}
