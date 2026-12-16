/* rdcu_nc_mbox.h - the 9x rendezvous between rdcucm and a native miniport.
 *
 * Frozen with design record 0267 sections 3.1 to 3.3.
 */
#ifndef RDCU_NC_MBOX_H
#define RDCU_NC_MBOX_H

/* Include order: the kit header (ndis.h) first where the file includes one,
 * then this. */
#include "rdcu_nc.h"

#include "../../rdcu_cmnet.h"

/* Finding it: the VMM service Get_DDB(Undefined_Device_ID = 0, "RDCUPFW ")
 * returns RDCUPFW.VXD's DDB; its DDB_Reference_Data (DDB + 2Ch) is the
 * address of one RDCU_MBOX in the VxD's locked data, valid while the VxD is
 * loaded (static, never unloads). Both sides check Magic, Version, Size
 * and Slots. */
#define RDCU_MBOX_DDB_NAME      "RDCUPFW "
#define RDCU_MBOX_MAGIC         0x3158424DUL        /* 'MBX1' */
#define RDCU_MBOX_VERSION       1UL
#define RDCU_MBOX_SLOTS         4UL                 /* one per NHI ordinal */

/* Slot states. */
#define RDCU_MBOX_EMPTY         0UL   /* nothing published */
#define RDCU_MBOX_PUBLISHED     1UL   /* Table valid, no miniport owns it */
#define RDCU_MBOX_CLAIMED       2UL   /* a miniport owns it (Owner) */
#define RDCU_MBOX_REVOKED       3UL   /* Table withdrawn; owner must release */

/* The slot's volatile 32-bit words are read and written with interlocked
 * operations. Writers are named beside the fields. Structure
 * fields (Table, OpenCallbacks, OpenConfig) are written by their one writer
 * before the interlocked Seq or State write that publishes them, and are read
 * only after it. A reader that sees State PUBLISHED or CLAIMED reads
 * Generation before and after it reads anything else and discards the read if
 * it changed.
 *
 * REFERENCES AND RELEASE. rdcucm's publish reference (taken by cmNetFill)
 * belongs to the slot; rdcucm drops it itself after a revoke. A claimant takes
 * its OWN InterfaceReference after its claim compare-exchange succeeds, and at
 * release calls InterfaceDereference FIRST, then compare-exchanges State
 * CLAIMED -> PUBLISHED. If that compare-exchange fails because the slot is
 * REVOKED, the claimant writes Released = 1 (exactly once) and nothing else; it
 * does the same at once, without the compare-exchange, if it finds the slot
 * REVOKED after its claim and before it took the reference. The claimant reads
 * Table and Generation only AFTER its claim has succeeded, never before, so a
 * claim that succeeds against a newer publication than the one it saw is
 * simply a claim of that publication. Only a revoked claimant writes
 * Released = 1. rdcucm clears it before leaving REVOKED, after the
 * claimant has finished. Claims are exclusive.
 *
 * TRANSITIONS. After ending service, rdcucm exchanges State to REVOKED,
 * then increments Generation. If the prior state was CLAIMED, it waits
 * for Released == 1 or Owner == 0xFFFFFFFF in cmNetMboxWithdraw's loop
 * (CM_NET_REF_WAIT_MS). A timeout retains the slot and its publish
 * reference for a later retry. A claimant checks
 * State as well as Generation when accepting a result: State can already
 * be REVOKED before the generation increment becomes visible. Once no
 * claimant is outstanding, rdcucm retires any pending request sequences,
 * drops its publish reference, clears Released and Owner, and sets State
 * EMPTY. A new publication starts in EMPTY.
 *
 * ABANDONED. Owner == 0xFFFFFFFF means that the claimant detached its
 * resident callback record, drained forwarding calls, posted Close
 * without waiting, and transferred its InterfaceReference to rdcucm.
 * If Close was already posted, the claimant leaves its sequence as is.
 * If the slot is already REVOKED, the claimant leaves the request
 * sequences as they are because the publisher is already ending service.
 * The interlocked Owner write is the claimant's last slot access. The
 * claimant never writes Released and never calls InterfaceDereference.
 * A new claimant writes its own Owner cookie after claiming as usual.
 *
 * After ending service on revoke, rdcucm accepts either Released == 1
 * or Owner == 0xFFFFFFFF for a formerly CLAIMED slot. It tests both
 * conditions throughout the wait, including on retries of a timed-out
 * revoke. In the ABANDONED case rdcucm drops the claimant's reference
 * itself, once, in addition to its publish reference. It retires both
 * request sequences, clears Released and sets EMPTY. A claimant that
 * signals Released still drops its own reference before signalling.
 *
 * The publisher skips outstanding Open and Close requests once it
 * observes ABANDONED. An already selected Close may finish harmlessly
 * because the resident record has been detached. If a selected Open
 * races with abandonment, the publisher still ends service and drains
 * publisher-side callbacks before retiring or reusing the slot.
 *
 * REQUESTS AND CLOSE. Normal release requires the service closed and all
 * requests finished. On observing REVOKED, the claimant completes any
 * outstanding Open locally with XHCI_CM_NET_E_STATE and any pending or
 * subsequent Close locally with XHCI_CM_NET_OK, without updating the shared
 * request or done words. It makes no further mailbox access after signalling
 * Released. After the claimant is gone, rdcucm catches each DoneSeq up to
 * its ReqSeq (OpenStatus = XHCI_CM_NET_E_STATE before an abandoned Open's
 * DoneSeq). A new claimant increments the current ReqSeq for each posted
 * request. This prevents a revoked request from running on the next table. */
typedef struct _RDCU_MBOX_SLOT {
    volatile RDCU_U32 State;       /* rdcucm: EMPTY/PUBLISHED/REVOKED;
                                    * publish writes Table and Generation first;
                                    * miniport: PUBLISHED -> CLAIMED by
                                    * compare-exchange, CLAIMED -> PUBLISHED
                                    * after InterfaceDereference */
    volatile RDCU_U32 Generation;  /* rdcucm: +1 at every publish and revoke */
    volatile RDCU_U32 Owner;       /* Owner is a claimant cookie or 0xFFFFFFFF (ABANDONED). The claimant
                                    * sets the cookie after claiming and may replace it with ABANDONED
                                    * once after taking its reference. Before making a new publication
                                    * visible, the publisher clears Owner so a revoke racing with a new
                                    * claim cannot mistake a stale marker for a transferred reference. */
    volatile RDCU_U32 Released;    /* miniport: 1 on REVOKED after its last use;
                                    * rdcucm clears it before leaving REVOKED */
    XHCI_CM_NET_INTERFACE Table;   /* rdcucm: a copy, holding one reference */
    /* Open request: the miniport writes everything but OpenDoneSeq and
     * OpenStatus, then increments OpenReqSeq last. rdcucm's thread performs
     * Open when OpenReqSeq != OpenDoneSeq, then writes OpenStatus and sets
     * OpenDoneSeq = OpenReqSeq last. */
    volatile RDCU_U32 OpenReqSeq;           /* miniport */
    XHCI_CM_NET_CALLBACKS OpenCallbacks;    /* miniport */
    void * volatile OpenContext;             /* miniport */
    XHCI_CM_NET_CONFIG OpenConfig;          /* miniport */
    volatile RDCU_U32 OpenDoneSeq;          /* rdcucm */
    volatile long OpenStatus;               /* rdcucm: XHCI_CM_NET_* */
    /* Close request, the same way: CloseReqSeq (miniport), CloseDoneSeq
     * (rdcucm). After CloseDoneSeq matches, no callback comes. */
    volatile RDCU_U32 CloseReqSeq;          /* miniport */
    volatile RDCU_U32 CloseDoneSeq;         /* rdcucm */
} RDCU_MBOX_SLOT;

typedef struct _RDCU_MBOX {
    RDCU_U32 Magic;                /* RDCUPFW.VXD, at its init */
    RDCU_U32 Version;
    RDCU_U32 Size;                 /* sizeof(RDCU_MBOX) */
    RDCU_U32 Slots;                /* RDCU_MBOX_SLOTS */
    RDCU_MBOX_SLOT Slot[RDCU_MBOX_SLOTS];
} RDCU_MBOX;

#endif /* RDCU_NC_MBOX_H */
