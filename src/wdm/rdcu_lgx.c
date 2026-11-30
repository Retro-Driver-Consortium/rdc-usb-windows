/*
 * rdcu_lgx.c - the log export's door, the pure half (rdcu_lgx.h; design
 * record 0064, section 3).
 *
 * DDK-free: no Windows type. C89. IRQL: any; nothing here takes a lock or
 * calls a service.
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 */

#include "rdcu_lgx.h"

/* rdculogx.h's restatement of the image held to rdcuhost.h's values: a
   negative array size stops the build where one differs. */
#define LGX_SAME(name, a, b) typedef char name[((a) == (b)) ? 1 : -1]

LGX_SAME(lgxSameMagic, RDCU_LGX_MAGIC, RDCU_LOG_MAGIC);
LGX_SAME(lgxSameVersion, RDCU_LGX_VERSION, RDCU_LOG_VERSION);
LGX_SAME(lgxSameHeader, RDCU_LGX_OUT_MIN, RDCU_LOG_HEADER_BYTES);
LGX_SAME(lgxSameH0, RDCU_LGX_H_MAGIC, RDCU_LOGH_MAGIC);
LGX_SAME(lgxSameH1, RDCU_LGX_H_VERSION, RDCU_LOGH_VERSION);
LGX_SAME(lgxSameH2, RDCU_LGX_H_HEADER_BYTES, RDCU_LOGH_HEADER_BYTES);
LGX_SAME(lgxSameH3, RDCU_LGX_H_TOTAL_BYTES, RDCU_LOGH_TOTAL_BYTES);
LGX_SAME(lgxSameH4, RDCU_LGX_H_FLAGS, RDCU_LOGH_FLAGS);
LGX_SAME(lgxSameH5, RDCU_LGX_H_ENTRY_BYTES, RDCU_LOGH_ENTRY_BYTES);
LGX_SAME(lgxSameH6, RDCU_LGX_H_ENTRIES, RDCU_LOGH_ENTRIES);
LGX_SAME(lgxSameH7, RDCU_LGX_H_ENTRIES_AT, RDCU_LOGH_ENTRIES_AT);
LGX_SAME(lgxSameH8, RDCU_LGX_H_CONTRACT, RDCU_LOGH_CONTRACT);
LGX_SAME(lgxSameH9, RDCU_LGX_H_CORE, RDCU_LOGH_CORE);
LGX_SAME(lgxSameH10, RDCU_LGX_H_CLOCK_MS, RDCU_LOGH_CLOCK_MS);
LGX_SAME(lgxSameH11, RDCU_LGX_H_NEEDED_BYTES, RDCU_LOGH_NEEDED_BYTES);
LGX_SAME(lgxSameH12, RDCU_LGX_H_MODE, RDCU_LOGH_MODE);
LGX_SAME(lgxSameF1, RDCU_LGX_F_HEADER_ONLY, RDCU_LOGF_HEADER_ONLY);
LGX_SAME(lgxSameF2, RDCU_LGX_F_NO_TEXT_RING, RDCU_LOGF_NO_TEXT_RING);
LGX_SAME(lgxSameF3, RDCU_LGX_F_CUT_BY_MAX, RDCU_LOGF_CUT_BY_MAX);
LGX_SAME(lgxSameE0, RDCU_LGX_E_KIND, RDCU_LOGE_KIND);
LGX_SAME(lgxSameE1, RDCU_LGX_E_INSTANCE, RDCU_LOGE_INSTANCE);
LGX_SAME(lgxSameE2, RDCU_LGX_E_VERSION, RDCU_LOGE_VERSION);
LGX_SAME(lgxSameE3, RDCU_LGX_E_FLAGS, RDCU_LOGE_FLAGS);
LGX_SAME(lgxSameE4, RDCU_LGX_E_OFFSET, RDCU_LOGE_OFFSET);
LGX_SAME(lgxSameE5, RDCU_LGX_E_BYTES, RDCU_LOGE_BYTES);
LGX_SAME(lgxSameE6, RDCU_LGX_E_EPOCH, RDCU_LOGE_EPOCH);
LGX_SAME(lgxSameE7, RDCU_LGX_E_FIRST, RDCU_LOGE_FIRST);
LGX_SAME(lgxSameE8, RDCU_LGX_E_NEXT, RDCU_LOGE_NEXT);
LGX_SAME(lgxSameE9, RDCU_LGX_E_LOST, RDCU_LOGE_LOST);
LGX_SAME(lgxSameE10, RDCU_LGX_E_UNITS, RDCU_LOGE_UNITS);
LGX_SAME(lgxSameK1, RDCU_LGX_K_TEXT, RDCU_LOG_KIND_TEXT);
LGX_SAME(lgxSameK2, RDCU_LGX_K_COUNTS, RDCU_LOG_KIND_EXPORT_COUNTS);
LGX_SAME(lgxSameK3, RDCU_LGX_K_CTL_IDENT, RDCU_LOG_KIND_CTL_IDENT);
LGX_SAME(lgxSameK4, RDCU_LGX_K_XHCI_NOTES, RDCU_LOG_KIND_XHCI_NOTES);
LGX_SAME(lgxSameK5, RDCU_LGX_K_XHCI_STATE, RDCU_LOG_KIND_XHCI_LOG_STATE);
LGX_SAME(lgxSameK6, RDCU_LGX_K_XHCI_COUNTERS, RDCU_LOG_KIND_XHCI_COUNTERS);
LGX_SAME(lgxSameS1, RDCU_LGX_S_CUT, RDCU_LOGS_CUT);
LGX_SAME(lgxSameS2, RDCU_LGX_S_CUT_BY_MAX, RDCU_LOGS_CUT_BY_MAX);
LGX_SAME(lgxSameS3, RDCU_LGX_S_OFF, RDCU_LOGS_OFF);
LGX_SAME(lgxSameS4, RDCU_LGX_S_BUSY, RDCU_LOGS_BUSY);
LGX_SAME(lgxSameS5, RDCU_LGX_S_EMITTED, RDCU_LOGS_EMITTED);
LGX_SAME(lgxSameS6, RDCU_LGX_S_RESTARTED, RDCU_LOGS_RESTARTED);
LGX_SAME(lgxSameS7, RDCU_LGX_S_CLEARED, RDCU_LOGS_CLEARED);
LGX_SAME(lgxSameS8, RDCU_LGX_S_FUTURE, RDCU_LOGS_FUTURE);
LGX_SAME(lgxSameM0, RDCU_LGX_NEWEST, RDCU_LOG_NEWEST);
LGX_SAME(lgxSameM1, RDCU_LGX_FROM_CURSORS, RDCU_LOG_FROM_CURSORS);
LGX_SAME(lgxSameM2, RDCU_LGX_FROM_OLDEST, RDCU_LOG_FROM_OLDEST);

/* A little-endian word of the input. IRQL: any. */
static RDCU_U32 lgxGet32(const unsigned char *B, RDCU_U32 Off)
{
    return (RDCU_U32)B[Off] | ((RDCU_U32)B[Off + 1] << 8) |
           ((RDCU_U32)B[Off + 2] << 16) | ((RDCU_U32)B[Off + 3] << 24);
}

/* IRQL: any. */
RDCU_U32 RdcuLgxMake(RDCU_LGX_ASK *A, const unsigned char *In, RDCU_U32 InLen, RDCU_U32 OutLen,
                     RDCU_CTL *Ctl)
{
    RDCU_U32 mode = RDCU_LGX_NEWEST;
    RDCU_U32 count = 0;
    RDCU_U32 k;
    RDCU_U32 at;

    if (OutLen < RDCU_LGX_OUT_MIN) {
        return RDCU_LGX_ASK_SMALL;
    }
    if (InLen != 0) {
        if (In == RDCU_NULL || InLen < RDCU_LGX_IN_BYTES) {
            return RDCU_LGX_ASK_BAD;
        }
        mode = lgxGet32(In, RDCU_LGX_IN_O_MODE);
        count = lgxGet32(In, RDCU_LGX_IN_O_CURSORS);
        if (lgxGet32(In, RDCU_LGX_IN_O_VERSION) != RDCU_LGX_IN_VERSION ||
            lgxGet32(In, RDCU_LGX_IN_O_ZERO) != 0 || mode > RDCU_LGX_FROM_OLDEST ||
            count > RDCU_LGX_CUR_MAX || InLen != RDCU_LGX_IN_BYTES + count * RDCU_LGX_CUR_BYTES) {
            return RDCU_LGX_ASK_BAD;
        }
    }
    for (k = 0; k < count; k++) {
        at = RDCU_LGX_IN_BYTES + k * RDCU_LGX_CUR_BYTES;
        A->Cur[k].Kind = lgxGet32(In, at);
        A->Cur[k].Instance = lgxGet32(In, at + 4);
        A->Cur[k].Epoch = lgxGet32(In, at + 8);
        A->Cur[k].Next = lgxGet32(In, at + 12);
    }
    A->Ctl[0] = Ctl;
    A->Inst[0] = RDCU_LGX_INSTANCE;
    A->Ask.Size = (RDCU_U32)sizeof(RDCU_LOG_ASK);
    A->Ask.Version = RDCU_LOG_ASK_VERSION;
    A->Ask.Mode = mode;
    A->Ask.CtlCount = (Ctl != RDCU_NULL) ? 1UL : 0UL;
    A->Ask.Ctls = (Ctl != RDCU_NULL) ? (RDCU_CTL *const *)A->Ctl : (RDCU_CTL *const *)RDCU_NULL;
    A->Ask.Instances = (Ctl != RDCU_NULL) ? (const RDCU_U32 *)A->Inst : (const RDCU_U32 *)RDCU_NULL;
    /* the cursors in their mode alone, as the ask takes them */
    if (mode == RDCU_LGX_FROM_CURSORS && count != 0) {
        A->Ask.Cursors = A->Cur;
        A->Ask.CursorCount = count;
    } else {
        A->Ask.Cursors = (const RDCU_LOG_CURSOR *)RDCU_NULL;
        A->Ask.CursorCount = 0;
    }
    return RDCU_LGX_ASK_OK;
}

/* IRQL: any. */
RDCU_U32 RdcuLgxAnswer(RDCU_STATUS St, RDCU_SIZE Bytes, RDCU_U32 OutLen, RDCU_U32 *Info)
{
    *Info = 0;
    if (St == RDCU_OK) {
        if (Bytes < (RDCU_SIZE)RDCU_LGX_OUT_MIN || Bytes > (RDCU_SIZE)OutLen) {
            return RDCU_LGX_ANS_FAILED;
        }
        *Info = (RDCU_U32)Bytes;
        return RDCU_LGX_ANS_OK;
    }
    if (St == RDCU_E_PARAM) {
        return RDCU_LGX_ANS_PARAM;
    }
    if (St == RDCU_E_NOT_SUPPLIED) {
        return RDCU_LGX_ANS_NOT_SUP;
    }
    return RDCU_LGX_ANS_FAILED;
}
