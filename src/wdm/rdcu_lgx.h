/*
 * rdcu_lgx.h - the log export's door, the pure half (design record 0064):
 * the request's input read into rdc-usb-core's ask (rdcuhost.h,
 * RDCU_LOG_ASK) and the export's answer turned into the request's. Built
 * by both WDM controller drivers, rdcuxhci.sys (src\wdm) and rdcuehci.sys
 * (src\wdm\ehci, by path), each of whose doors calls RdcuLogExport between
 * the two; held by tests\host\test_lgx.c.
 *
 * DDK-free: no Windows type. C89. IRQL: any; nothing here takes a lock or
 * calls a service.
 */

#ifndef RDCU_LGX_H
#define RDCU_LGX_H

#include "rdcuhost.h"
#include "rdculogx.h"

/* One request's ask, its cursors and its controller, kept apart from the
   system buffer, which the export overwrites (METHOD_BUFFERED: the input
   and the output are one buffer). */
typedef struct RdcuLgxAsk {
    RDCU_LOG_ASK    Ask;
    RDCU_LOG_CURSOR Cur[RDCU_LGX_CUR_MAX];
    RDCU_CTL       *Ctl[1];
    RDCU_U32        Inst[1];
} RDCU_LGX_ASK;

/* RdcuLgxMake's answers. */
#define RDCU_LGX_ASK_OK         0UL
#define RDCU_LGX_ASK_BAD        1UL     /* STATUS_INVALID_PARAMETER */
#define RDCU_LGX_ASK_SMALL      2UL     /* STATUS_BUFFER_TOO_SMALL */

/*
 * The ask of one request (rdculogx.h, the input): In of InLen bytes, read
 * before anything is written, for an output buffer of OutLen bytes; Ctl
 * the controller the answer covers, as instance RDCU_LGX_INSTANCE, or
 * RDCU_NULL for an answer of the image's text ring alone. Into *A, whose
 * Ask points into *A itself. Returns RDCU_LGX_ASK_SMALL for OutLen below
 * RDCU_LGX_OUT_MIN, before the input is read; RDCU_LGX_ASK_BAD, *A
 * unspecified, for an input of another length than none or
 * RDCU_LGX_IN_BYTES with its cursors, of another version, with word 3 not
 * 0, a mode not listed, more than RDCU_LGX_CUR_MAX cursors, or In
 * RDCU_NULL with InLen above 0.
 */
RDCU_U32 RdcuLgxMake(RDCU_LGX_ASK *A, const unsigned char *In, RDCU_U32 InLen, RDCU_U32 OutLen,
                     RDCU_CTL *Ctl);

/* The answer's kinds (RdcuLgxAnswer). */
#define RDCU_LGX_ANS_OK         0UL     /* STATUS_SUCCESS, *Info bytes */
#define RDCU_LGX_ANS_PARAM      1UL     /* STATUS_INVALID_PARAMETER, 0 bytes */
#define RDCU_LGX_ANS_NOT_SUP    2UL     /* STATUS_NOT_SUPPORTED, 0 bytes */
#define RDCU_LGX_ANS_FAILED     3UL     /* STATUS_UNSUCCESSFUL, 0 bytes */

/*
 * The request's answer from the export's: St and Bytes as RdcuLogExport
 * answered into an output buffer of OutLen bytes; *Info the bytes to
 * return, 0 but for RDCU_LGX_ANS_OK. RDCU_OK with Bytes from
 * RDCU_LGX_OUT_MIN to OutLen is RDCU_LGX_ANS_OK; RDCU_OK with any other
 * count, which the export never answers, RDCU_LGX_ANS_FAILED, so that no
 * byte past the buffer is claimed; RDCU_E_PARAM RDCU_LGX_ANS_PARAM;
 * RDCU_E_NOT_SUPPLIED RDCU_LGX_ANS_NOT_SUP; any other status
 * RDCU_LGX_ANS_FAILED.
 */
RDCU_U32 RdcuLgxAnswer(RDCU_STATUS St, RDCU_SIZE Bytes, RDCU_U32 OutLen, RDCU_U32 *Info);

#endif /* RDCU_LGX_H */
