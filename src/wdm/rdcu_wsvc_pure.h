/*
 * rdcu_wsvc_pure.h - the kernel-free parts of the shared host unit that
 * rdcuxhci.sys and rdcuehci.sys both build (design record 0060, section 8),
 * and the pure parts of rdcuxhci.sys's transfer model that the cutover of
 * that record (its sections 6 and 7) will call, laid out here so that one
 * host suite holds them before the cutover is built (its section 13).
 *
 * Built into both images and into the host suite
 * (tests/host/test_wsvc.c), so it includes nothing of a kit and nothing of
 * the core: its types are its own, the same widths as the kits' (ULONG 32
 * bits, as rdcutypes.h asserts for the core), chosen on the host's LP64 as
 * rdcuhost.h chooses them.
 *
 * What is shared (section 8; question 1412, answer (a)): the sleep's
 * arithmetic over a clock that moves in steps, the start's settings table
 * made from values read, the presentation's strings made ASCII and their
 * language, and the contract status to USBD status mapping. What the two
 * images keep to themselves is their kernel bodies of the contract's
 * services; this file holds only what needs no kernel.
 *
 * The transfer model's pure parts (section 6): the URB's fill into the
 * transfer and back, the split of a URB above the limits, the transfer's
 * references and submission number, the one-transfer cancel, the bounce
 * block's disposal, the isochronous packets' exact statuses, the
 * presentation's generation, and the deferred gate's words.
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 */

#ifndef RDCU_WSVC_PURE_H
#define RDCU_WSVC_PURE_H

/* Fixed widths, as rdcuhost.h's: long is 32 bits on the four toolchains
   (amd64 Windows is LLP64); where long is 64 bits (an LP64 build host),
   int is taken for the 32-bit words. */
#if defined(_WIN64)
typedef unsigned long  RDCU_WSVC_U32;
typedef long           RDCU_WSVC_I32;
#elif defined(__LP64__) || defined(_LP64)
typedef unsigned int   RDCU_WSVC_U32;
typedef int            RDCU_WSVC_I32;
#else
typedef unsigned long  RDCU_WSVC_U32;
typedef long           RDCU_WSVC_I32;
#endif
typedef unsigned char  RDCU_WSVC_U8;
typedef unsigned short RDCU_WSVC_U16;

/* ------------------------------------------------------------------ */
/* The contract's statuses (rdcuhost.h) and the USBD statuses         */
/* ------------------------------------------------------------------ */

/* The first nine keep WINUSB 1.4's values (usbnt.h's USB_ERR_*), as the
   contract's do, so that the mapping below answers the same for both
   images. */
#define RDCU_WSVC_OK               0L
#define RDCU_WSVC_E_STALL          (-1L)
#define RDCU_WSVC_E_IO             (-2L)
#define RDCU_WSVC_E_TIMEOUT        (-3L)
#define RDCU_WSVC_E_CANCELLED      (-4L)
#define RDCU_WSVC_E_GONE           (-5L)
#define RDCU_WSVC_E_NOMEM          (-6L)
#define RDCU_WSVC_E_PARAM          (-7L)
#define RDCU_WSVC_E_BABBLE         (-8L)
#define RDCU_WSVC_E_BUSY           (-9L)
#define RDCU_WSVC_E_REFUSED        (-10L)
#define RDCU_WSVC_E_NOT_SUPPLIED   (-11L)
#define RDCU_WSVC_E_SHORT          (-12L)
#define RDCU_WSVC_E_FAILED         (-13L)
#define RDCU_WSVC_E_NOBW           (-14L)
#define RDCU_WSVC_E_KEPT           (-15L)
#define RDCU_WSVC_E_LOST           (-16L)
#define RDCU_WSVC_E_FRAME          (-17L)

/* The USBD statuses the mapping and the isochronous write-back reach,
   transcribed from the DDK's usbdi.h and the core's xhci_xfer.h rather
   than recalled (the core's test pins its copy from a second hand-typed
   one). USBD_ERROR is "(USBD_STATUS)(Status) < 0", bit 31. */
#define RDCU_WSVC_USBD_SUCCESS              ((RDCU_WSVC_I32)0x00000000L)
#define RDCU_WSVC_USBD_CANCELED             ((RDCU_WSVC_I32)0x00010000L)
#define RDCU_WSVC_USBD_STALL_PID            ((RDCU_WSVC_I32)0xC0000004L)
#define RDCU_WSVC_USBD_DEV_NOT_RESPONDING   ((RDCU_WSVC_I32)0xC0000005L)
#define RDCU_WSVC_USBD_DATA_OVERRUN         ((RDCU_WSVC_I32)0xC0000008L)
#define RDCU_WSVC_USBD_DATA_UNDERRUN        ((RDCU_WSVC_I32)0xC0000009L)
#define RDCU_WSVC_USBD_BUFFER_OVERRUN       ((RDCU_WSVC_I32)0xC000000CL)
#define RDCU_WSVC_USBD_NOT_ACCESSED         ((RDCU_WSVC_I32)0xC000000FL)
#define RDCU_WSVC_USBD_XACT_ERROR           ((RDCU_WSVC_I32)0xC0000011L)
#define RDCU_WSVC_USBD_BABBLE_DETECTED      ((RDCU_WSVC_I32)0xC0000012L)
#define RDCU_WSVC_USBD_DEVICE_GONE          ((RDCU_WSVC_I32)0xC0007000L)
#define RDCU_WSVC_USBD_NO_BANDWIDTH         ((RDCU_WSVC_I32)0x80000700L)
#define RDCU_WSVC_USBD_INTERNAL_HC_ERROR    ((RDCU_WSVC_I32)0x80000800L)
#define RDCU_WSVC_USBD_INVALID_PARAMETER    ((RDCU_WSVC_I32)0x80000300L)
#define RDCU_WSVC_USBD_INVALID_PIPE_HANDLE  ((RDCU_WSVC_I32)0x80000600L)
#define RDCU_WSVC_USBD_INSUFFICIENT_RESOURCES ((RDCU_WSVC_I32)0xC0001000L)

/* ------------------------------------------------------------------ */
/* The sleep's arithmetic (section 8)                                  */
/* ------------------------------------------------------------------ */

/* The coarsest step the sleep's clock moves by (RdcuSvcClockMs's
   resolution, at most 16 ms) and the longest piece, which with its margin
   stays within the delay call's cap and far below half the clock's range
   (rdcu_hcd_svc.c, RdcuSvcSleep). */
#define RDCU_WSVC_SLEEP_CLOCK_STEP_MS   16UL
#define RDCU_WSVC_SLEEP_PIECE_MS \
    (400000UL - RDCU_WSVC_SLEEP_CLOCK_STEP_MS - 1UL)

/* A sleep cut into pieces over a clock that moves in steps: the caller
   begins the sleep, takes one piece at a time, waits until the clock's
   elapsed from the piece's start reaches the piece's Need, and takes the
   next. A piece is never reported early: its Need is the piece plus one
   step and a millisecond. */
typedef struct RdcuWsvcSleep {
    RDCU_WSVC_U32   Left;   /* the sleep not yet begun */
    RDCU_WSVC_U32   Need;   /* the target elapsed of the piece begun */
} RDCU_WSVC_SLEEP;

/* Begins a sleep of Ms ms: nothing begun, so the caller's next step is
   RdcuWsvcSleepNext. IRQL: any; no lock held. */
void RdcuWsvcSleepBegin(RDCU_WSVC_SLEEP *S, RDCU_WSVC_U32 ms);

/* Takes the next piece: S->Need its target elapsed. Returns 1 with a piece,
   0 when the sleep is done. IRQL: any; the caller serializes. */
int RdcuWsvcSleepNext(RDCU_WSVC_SLEEP *S);

/* Whether the piece begun is over: the clock's elapsed from the piece's
   start has reached S->Need. IRQL: any; no lock held. */
int RdcuWsvcSleepOver(const RDCU_WSVC_SLEEP *S, RDCU_WSVC_U32 elapsed);

/* ------------------------------------------------------------------ */
/* The start's settings table (section 8)                              */
/* ------------------------------------------------------------------ */

/* The settings of rdcuhost.h's table, version 3, one row per index, with
   their defaults. */
#define RDCU_WSVC_SET_XHCI_COMMAND_TIMEOUT_MS  0UL
#define RDCU_WSVC_SET_OHCI_OUT_PACKETS         1UL
#define RDCU_WSVC_SET_DEBUG_LEVEL              2UL
#define RDCU_WSVC_SET_HUB_MULTI_TT             3UL
#define RDCU_WSVC_SET_USB3_HUBS                4UL
#define RDCU_WSVC_SET_VENDOR_CONFIG            5UL
#define RDCU_WSVC_SET_AMD_SMBUS_REV            6UL
#define RDCU_WSVC_SET_MAX_PCI_BUS              7UL
#define RDCU_WSVC_SET_COUNT                    8UL
#define RDCU_WSVC_SET_TABLE_VERSION            3UL

#define RDCU_WSVC_SET_ABSENT   0UL
#define RDCU_WSVC_SET_FOUND    1UL
#define RDCU_WSVC_SET_INVALID  2UL

/* One row of the table the host gives RdcuCtlStart: the setting's index,
   the value (the default where the value read was absent or invalid) and
   the state. */
typedef struct RdcuWsvcSetting {
    RDCU_WSVC_U32   Id;
    RDCU_WSVC_U32   Value;
    RDCU_WSVC_U32   State;
} RDCU_WSVC_SETTING;

/* The table made from the values read: Out[0..RDCU_WSVC_SET_COUNT), entry
   i with Id i, the value read where State[i] is FOUND, the setting's
   default otherwise, and the state. Returns RDCU_WSVC_SET_COUNT. The value
   is passed as read, unchecked: what a value means is the core's. IRQL:
   any; no lock held. */
RDCU_WSVC_U32 RdcuWsvcSettingsMake(const RDCU_WSVC_U32 *Values,
                                   const RDCU_WSVC_U8 *State,
                                   RDCU_WSVC_SETTING *Out);

/* ------------------------------------------------------------------ */
/* The presentation's strings (section 8)                              */
/* ------------------------------------------------------------------ */

/* The language of English, United States, preferred over the rest. */
#define RDCU_WSVC_LANG_ENGLISH_US   0x0409UL

/* The language id a presentation reads its strings in, from string
   descriptor 0's list of language ids (USB 2.0, section 9.6.7): English,
   United States (0x0409) when the list holds it, else the first id; 0 when
   the list is empty, is not a string descriptor (type 3) or is shorter
   than its bLength claims. Desc is the descriptor's bytes, Len the count
   read. IRQL: any; no lock held. */
RDCU_WSVC_U32 RdcuEhciLangPick(const RDCU_WSVC_U8 *Desc, RDCU_WSVC_U32 Len);

/* A string descriptor made ASCII: each UTF-16LE code unit's low byte (a
   byte above 7Fh is passed through, so a string not really ASCII keeps its
   low byte), stopped at the first NUL, and the result NUL-terminated
   within OutCapacity bytes. Returns the bytes written without the NUL; a
   negative value when Desc is NULL, is not a string descriptor (type 3),
   is shorter than its bLength claims, or Len is shorter than two bytes.
   IRQL: any; no lock held. */
RDCU_WSVC_I32 RdcuEhciStringAscii(const RDCU_WSVC_U8 *Desc, RDCU_WSVC_U32 Len,
                                  char *Out, RDCU_WSVC_U32 OutCapacity);

/* ------------------------------------------------------------------ */
/* The contract status to USBD status mapping (section 8)              */
/* ------------------------------------------------------------------ */

/* The contract status to USBD status (rdcuehci.sys's UsbdStatus,
   usbdi.c): what a URB's header carries for the transfer's status, the
   finer engine code (the core's Core[1]) aside. IRQL: any; no lock held. */
RDCU_WSVC_I32 RdcuWsvcStatusUsbd(RDCU_WSVC_I32 status);

/* The inverse, the core's mapping of an engine's USBD code to the
   contract's status (notes-wdm-executor-move.md, section 13.1; the
   adapter's xhciAdaptStatusOf): SUCCESS to OK, CANCELED to CANCELLED,
   DEVICE_GONE to GONE, any other code to IO. IRQL: any; no lock held. */
RDCU_WSVC_I32 RdcuWsvcUsbdStatus(RDCU_WSVC_I32 usbd);

/* ------------------------------------------------------------------ */
/* The transfer model's pure parts (section 6)                         */
/* ------------------------------------------------------------------ */

/* Direction and flags of a transfer (rdcuhost.h). */
#define RDCU_WSVC_DIR_OUT           0UL
#define RDCU_WSVC_DIR_IN            1UL
#define RDCU_WSVC_XFER_SHORT_OK     0x00000001UL
#define RDCU_WSVC_XFER_ZERO_PACKET  0x00000002UL

#define RDCU_WSVC_ISO_ASAP          0UL
#define RDCU_WSVC_ISO_AT_FRAME      1UL

/* One isochronous packet's host view: Offset and Length are the URB's
   (the transfer fills the same), Actual and Status the transfer's at the
   completion, and the exact USBD status the URB's packet carries is copied
   from the array the core filled beside the transfer (RdcuWsvcIsoStatuses,
   below), never from the packet's own Status. */
typedef struct RdcuWsvcIsoPacket {
    RDCU_WSVC_U32   Offset;
    RDCU_WSVC_U32   Length;
    RDCU_WSVC_U32   Actual;
    RDCU_WSVC_I32   Status;
} RDCU_WSVC_ISO_PACKET;

/* The fields a URB's dispatch gives the transfer and the callback writes
   back (record 0060, section 6.2): a control URB gives Setup and its data
   stage's Length; a bulk or interrupt URB gives Length and its direction;
   an isochronous URB gives the packets, their count, the start policy and
   the start frame. TransferBufferLength and Status are the callback's. */
typedef struct RdcuWsvcUrb {
    RDCU_WSVC_U8    Setup[8];
    RDCU_WSVC_U32   Length;
    RDCU_WSVC_U32   Direction;              /* RDCU_WSVC_DIR_* */
    RDCU_WSVC_U32   Flags;                  /* RDCU_WSVC_XFER_* */
    RDCU_WSVC_U32   StreamId;
    RDCU_WSVC_U32   PacketCount;            /* isochronous */
    RDCU_WSVC_U32   StartPolicy;            /* RDCU_WSVC_ISO_* */
    RDCU_WSVC_U32   StartFrame;
    RDCU_WSVC_U32   TransferBufferLength;   /* the callback writes */
    RDCU_WSVC_I32   Status;                 /* the callback writes: USBD */
} RDCU_WSVC_URB;

/* The transfer the URB becomes (record 0060, section 6.2): the fields the
   dispatch fills; Actual and Status are the core's at the callback. */
typedef struct RdcuWsvcXfer {
    RDCU_WSVC_U8    Setup[8];
    RDCU_WSVC_U32   Length;
    RDCU_WSVC_U32   Actual;
    RDCU_WSVC_U32   Direction;              /* RDCU_WSVC_DIR_* */
    RDCU_WSVC_U32   Flags;                  /* RDCU_WSVC_XFER_* */
    RDCU_WSVC_U32   StreamId;
    RDCU_WSVC_U32   PacketCount;            /* isochronous */
    RDCU_WSVC_U32   StartPolicy;            /* RDCU_WSVC_ISO_* */
    RDCU_WSVC_U32   StartFrame;
    RDCU_WSVC_I32   Status;                 /* RDCU_WSVC_OK or E_* */
} RDCU_WSVC_XFER;

/* The fill, field by field, from the URB's dispatch into the transfer:
   Setup, Length, Direction, Flags, StreamId and, for an isochronous URB
   (PacketCount not 0), the packet count, start policy and start frame; the
   transfer's Actual and Status are left as the caller set them. IRQL: any;
   no lock held. */
void RdcuWsvcXferFill(const RDCU_WSVC_URB *Urb, RDCU_WSVC_XFER *Xfer);

/* The inverse, the callback's write-back: the URB's TransferBufferLength
   from the transfer's Actual, its Status from the transfer's Status mapped
   to USBD (RdcuWsvcStatusUsbd). An isochronous URB's packets are
   RdcuWsvcIsoStatuses'. IRQL: any; no lock held. */
void RdcuWsvcXferBack(const RDCU_WSVC_XFER *Xfer, RDCU_WSVC_URB *Urb);

/* The page the contract's page lists are made of (rdcuhost.h's
   RDCU_PAGE_SIZE). */
#define RDCU_WSVC_PAGE_SIZE     4096UL

/* The split of a bulk or interrupt URB above the limits (record 0060,
   section 6.2): the URB's Length bytes are made several transfers in turn,
   each at most the room the page list's limit leaves after its first
   byte's PageOffset and, unless it is the last piece, ending on a whole
   packet of the endpoint, so that every piece but the last is whole
   packets. IRQL: any; the caller serializes on one split. */
typedef struct RdcuWsvcSplit {
    RDCU_WSVC_U32   Left;       /* the URB's bytes not yet made into pieces */
    RDCU_WSVC_U32   Done;       /* the pieces' actual bytes, summed */
    RDCU_WSVC_U32   PageOffset; /* the next piece's first byte in its page */
} RDCU_WSVC_SPLIT;

/* RdcuWsvcSplitNext's refusal: no piece would reduce the bytes left. */
#define RDCU_WSVC_SPLIT_REFUSED  (-1)

/* RdcuWsvcSplitAfter's answers. */
#define RDCU_WSVC_SPLIT_END     0   /* this piece ends the URB */
#define RDCU_WSVC_SPLIT_MORE    1   /* another piece follows */

/* Begins a split of Length bytes whose first byte is pageOffset bytes into
   its page (the contract's PageOffset); a value past a page is taken
   modulo it. IRQL: any; no lock held. */
void RdcuWsvcSplitBegin(RDCU_WSVC_SPLIT *S, RDCU_WSVC_U32 length,
                        RDCU_WSVC_U32 pageOffset);

/* The next piece into *Piece, *Last set when it ends the URB. Returns 1
   with a piece, 0 when nothing is left, and RDCU_WSVC_SPLIT_REFUSED when
   no piece would reduce the bytes left: the room left of limit after
   PageOffset is 0 (a limit of 0, or an offset at or past it) while bytes
   are left, or is under one whole packet with maxPacket 0 or below it. A
   refused call writes neither *Piece nor *Last and leaves the split as it
   was; the caller ends the URB rather than iterating. Every successful
   call reduces Left by the piece and moves PageOffset by it, so a caller
   that loops on 1 ends. IRQL: any; the caller serializes. */
int RdcuWsvcSplitNext(RDCU_WSVC_SPLIT *S, RDCU_WSVC_U32 limit,
                      RDCU_WSVC_U32 maxPacket, RDCU_WSVC_U32 *Piece,
                      int *Last);

/* What follows one piece's callback (record 0060, section 6.2): the
   piece's actual bytes added to Done, the URB's length being the sum of
   the bytes done. Answers RDCU_WSVC_SPLIT_MORE when the caller submits the
   next piece, and RDCU_WSVC_SPLIT_END when this piece ends the URB, with
   *EndStatus the URB's status, written then alone: the piece's own when it
   ended in error; otherwise a short IN's (fewer bytes than asked for) or
   the last piece's; or RDCU_WSVC_E_CANCELLED for a cancel latched with
   bytes left, a last piece that ended short included. A piece in error's
   status stands over the latch. An actual past the piece is counted as the
   piece. IRQL: any; the caller serializes. */
int RdcuWsvcSplitAfter(RDCU_WSVC_SPLIT *S, int last,
                       RDCU_WSVC_U32 direction, RDCU_WSVC_U32 piece,
                       RDCU_WSVC_U32 actual, RDCU_WSVC_I32 status,
                       int cancelled, RDCU_WSVC_I32 *EndStatus);

/* Whether a piece carries the zero-length packet (rdcuhost.h,
   RDCU_XFER_ZERO_PACKET): the URB asked it, the piece is the URB's last,
   the transfer is an OUT, its whole Length is not 0 and is a whole number
   of the endpoint's packets; set on the last piece alone. IRQL: any; no
   lock held. */
int RdcuWsvcSplitZero(int zeroPacket, int last, RDCU_WSVC_U32 direction,
                      RDCU_WSVC_U32 length, RDCU_WSVC_U32 maxPacket);

/* A transfer's references and submission number (record 0060, section
   6.2): one reference held from the dispatch to the URB's end, one taken
   by a cancel routine while the cancel spin lock still holds the IRP and
   let go after its call of the core. A cancel routine that finds the
   number changed or the URB ended does nothing. IRQL: any; the caller
   serializes the reference count. */
typedef struct RdcuWsvcXferLife {
    RDCU_WSVC_U32   Refs;   /* the references held */
    RDCU_WSVC_U32   Seq;    /* the submission number */
    RDCU_WSVC_U32   Ended;  /* the URB ended */
} RDCU_WSVC_XFER_LIFE;

/* A transfer made for a submission: one reference (the dispatch's), the
   number Seq, not ended. IRQL: any; no lock held. */
void RdcuWsvcXferLifeInit(RDCU_WSVC_XFER_LIFE *L, RDCU_WSVC_U32 seq);

/* A cancel routine naming the transfer and its submission Seq, its IRP
   still held by the cancel lock: 1 with a reference taken when the number
   still matches and the URB has not ended (the caller then calls the core
   and drops the reference), 0 to do nothing. IRQL: any; no lock held. */
int RdcuWsvcXferLifeCancel(RDCU_WSVC_XFER_LIFE *L, RDCU_WSVC_U32 seq);

/* The URB's end: the dispatch's reference dropped. Returns 1 when it was
   the last (the caller frees). IRQL: any; no lock held. */
int RdcuWsvcXferLifeEnd(RDCU_WSVC_XFER_LIFE *L);

/* A reference let go. Returns 1 when it was the last (the caller frees);
   0 otherwise, and a drop with none held is ignored. IRQL: any; the
   caller serializes. */
int RdcuWsvcXferLifeDrop(RDCU_WSVC_XFER_LIFE *L);

/* The one-transfer cancel's hardware part (record 0060, section 6.3): the
   named transfer's mark set, the pipe's CancelPending and the controller's
   CancelWork set in the same hold, the work entry then woken after the
   lock is let go; the pipe's other transfers' marks are neither read nor
   written, so they run on. IRQL: the caller holds the controller lock. */
typedef struct RdcuWsvcXferMark {
    RDCU_WSVC_U32   CancelRequested;    /* the core's mark */
} RDCU_WSVC_XFER_MARK;

typedef struct RdcuWsvcPipeCancel {
    RDCU_WSVC_U32   CancelPending;      /* the pipe's */
    RDCU_WSVC_U32   Xfers;              /* transfers on the pipe */
} RDCU_WSVC_PIPE_CANCEL;

typedef struct RdcuWsvcCtlCancel {
    RDCU_WSVC_U32   CancelWork;         /* the controller's */
} RDCU_WSVC_CTL_CANCEL;

/* Marks one transfer: its CancelRequested set, the pipe's CancelPending and
   the controller's CancelWork set. Returns 1 when the transfer was on the
   pipe (marked), 0 when it is not (nothing marked, nothing set). IRQL: any;
   the caller serializes on one controller. */
int RdcuWsvcCancelOne(RDCU_WSVC_CTL_CANCEL *ctl, RDCU_WSVC_PIPE_CANCEL *pipe,
                      RDCU_WSVC_XFER_MARK *xfer, int onPipe);

/* A mapped run that does not fit the contract's Pages form goes by a
   bounce block below 4 GB (record 0060, section 6.2): a transfer the core
   holds after a halt not proven is told kept and has no callback, so its
   block is kept with it for the run; a transfer whose callback runs frees
   its block in the callback. IRQL: any; no lock held. */
#define RDCU_WSVC_BOUNCE_FREE   0UL     /* freed in the callback */
#define RDCU_WSVC_BOUNCE_KEEP   1UL     /* kept for the run */

int RdcuWsvcBounceDispose(int hasBounce, int toldKept);

/* The isochronous packets' exact statuses (record 0060, section 6.2): each
   packet's exact USBD status copied from the array the core filled beside
   the transfer (ExactUsbd[i]) into the URB's packet Status, its Length
   from the transfer's packet Actual, so that two packets whose codes the
   coarse mapping both takes for RDCU_E_IO still reach the URB as two
   distinct USBD statuses. Returns the ErrorCount: every packet whose exact
   status is not SUCCESS. IRQL: any; no lock held. */
RDCU_WSVC_U32 RdcuWsvcIsoStatuses(RDCU_WSVC_I32 *UrbStatus,
                                  RDCU_WSVC_U32 *UrbLength,
                                  const RDCU_WSVC_U32 *Actual,
                                  const RDCU_WSVC_I32 *ExactUsbd,
                                  RDCU_WSVC_U32 PacketCount);

/* The presentation's generation (record 0060, section 7): the identity the
   host names a presentation by, which the PDO keeps from the device's
   RdcuDevInfo at the presentation and takes again at a dormant PDO's
   revival. IRQL: any; no lock held. */
typedef struct RdcuWsvcPdo {
    RDCU_WSVC_U32   Generation;     /* kept across the dormant interval */
    RDCU_WSVC_U32   Dormant;
} RDCU_WSVC_PDO;

/* A presentation: the PDO keeps the device's generation. IRQL: any; no
   lock held. */
void RdcuWsvcPdoPresent(RDCU_WSVC_PDO *pdo, RDCU_WSVC_U32 generation);

/* The PDO goes dormant, its generation kept. IRQL: any; no lock held. */
void RdcuWsvcPdoDormant(RDCU_WSVC_PDO *pdo);

/* A dormant PDO's revival: 1 when the device found again has the same
   generation as the one kept (the PDO is given back), 0 otherwise. IRQL:
   any; no lock held. */
int RdcuWsvcPdoRevive(RDCU_WSVC_PDO *pdo, RDCU_WSVC_U32 generation);

/* The deferred gate (record 0060, section 4; question 1408): one routine
   reached from every DPC, under a spin lock of the host's own, a running
   word and an owed word; a caller that finds running set sets owed and
   returns, one that finds it clear sets running, lets the lock go, runs
   RdcuCtlDeferred, takes the lock again and, finding owed set, clears it
   and runs again, else clears running. Recording owed work and giving up
   the gate are one hold, so no request is lost. IRQL: the caller holds the
   gate's lock. */
typedef struct RdcuWsvcGate {
    RDCU_WSVC_U32   Running;    /* a deferred run is in the gate */
    RDCU_WSVC_U32   Owed;       /* another run is owed */
} RDCU_WSVC_GATE;

/* A gate made clear. IRQL: any; no lock held. */
void RdcuWsvcGateInit(RDCU_WSVC_GATE *G);

/* A DPC reaches the gate: 1 when the caller enters (Running set, it runs
   RdcuCtlDeferred), 0 when it only records the request (Owed set) and
   returns. IRQL: the caller holds the gate's lock. */
int RdcuWsvcGateEnter(RDCU_WSVC_GATE *G);

/* The holder, back under the lock after RdcuCtlDeferred: 1 when work was
   owed meanwhile (Owed cleared, it runs again), 0 when the gate is let go
   (Running cleared). IRQL: the caller holds the gate's lock. */
int RdcuWsvcGateLeave(RDCU_WSVC_GATE *G);

/* An event wait's decision (rdcuhost.h, RdcuSvcEventWait: cancelled over
   signalled over timed out; design record 0060, step W3), made in the one
   hold where the event's state changes: RDCU_WSVC_WAIT_CANCELLED when the
   cancel word ends the wait (ended), the event untouched; else
   RDCU_WSVC_WAIT_SIGNALLED when the event is signalled, a synchronization
   event's signal taken (*signalled cleared, *wakeClear set so the host
   clears its wake), a notification event's left set; else
   RDCU_WSVC_WAIT_NONE, the event untouched. IRQL: the caller holds the
   event's lock. */
#define RDCU_WSVC_WAIT_NONE         0
#define RDCU_WSVC_WAIT_CANCELLED    1
#define RDCU_WSVC_WAIT_SIGNALLED    2

int RdcuWsvcWaitDecide(int ended, int sync, RDCU_WSVC_U32 *signalled,
                       int *wakeClear);

/* An event wait's course (rdcuhost.h, RdcuSvcEventWait), the host's kernel
   parts as calls: Decide (RdcuWsvcWaitDecide's answer, made in the
   event's lock), ClockMs (the contract's clock) and Slice (the event's wake
   waited on for at most the milliseconds given, which may end early). The
   decision is made before each slice and after the last; the answer is
   RDCU_WSVC_WAIT_CANCELLED or RDCU_WSVC_WAIT_SIGNALLED as the first decision
   that is not RDCU_WSVC_WAIT_NONE says, else RDCU_WSVC_WAIT_TIMED_OUT once
   Ms have passed on the clock or the poll cap is spent. The optional
   Capped callback runs once on poll exhaustion. Each slice is at most
   SliceMs when nonzero, so the cancel
   word is read again at least that often. The answer is never
   RDCU_WSVC_WAIT_NONE: an undecided wait goes on, a decided one ends, so a
   signalled event is answered signalled (issue 0034, where a signal was
   taken for undecided and every wait ran out its time). IRQL: the host's;
   the calls are the host's, this one takes no lock. */
#define RDCU_WSVC_WAIT_TIMED_OUT    3

typedef struct RdcuWsvcPoll {
    RDCU_WSVC_U32 Limit;
    RDCU_WSVC_U32 Left;
    RDCU_WSVC_U32 Sample;
    RDCU_WSVC_U32 Stalls;
} RDCU_WSVC_POLL;

/* IRQL: any; caller serializes the budget. StepMs == 0 is a whole wait. */
void RdcuWsvcPollBegin(RDCU_WSVC_POLL *Poll, RDCU_WSVC_U32 Sample,
                       RDCU_WSVC_U32 LimitMs, RDCU_WSVC_U32 StepMs);

/* IRQL: any; caller serializes the budget. Charge one unsuccessful look. */
int RdcuWsvcPollSpent(RDCU_WSVC_POLL *Poll, RDCU_WSVC_U32 Sample);

/* IRQL: the stall service's; caller serializes the budget. An
   unsuccessful look qualifies only after the sample survives 16 ms
   of guaranteed stalls. The next look rechecks the sample. */
int RdcuWsvcPollDue(RDCU_WSVC_POLL *Poll, RDCU_WSVC_U32 Sample,
                   void (*Stall)(RDCU_WSVC_U32 Us));

typedef struct RdcuWsvcWaitOps {
    int (*Decide)(void *Ctx);
    RDCU_WSVC_U32 (*ClockMs)(void *Ctx);
    void (*Slice)(void *Ctx, RDCU_WSVC_U32 Ms);
    void (*Stall)(RDCU_WSVC_U32 Us);
    void (*Capped)(void *Ctx);
} RDCU_WSVC_WAIT_OPS;

int RdcuWsvcWaitRun(const RDCU_WSVC_WAIT_OPS *Ops, void *Ctx,
                    RDCU_WSVC_U32 Ms, RDCU_WSVC_U32 SliceMs);

/* ------------------------------------------------------------------ */
/* Step W4's pure parts (record 0060, sections 6.2 and 6.3)            */
/* ------------------------------------------------------------------ */

/* A piece's page list made from the runs its map gives (record 0060,
   section 6.2; rdcu_hcd_dma.c): the contract's form is a list of whole
   aligned pages, the data beginning First bytes into the first and ending
   anywhere in the last, so every run but the piece's first must begin on
   a page and every run but its last must end on one. Runs are added in
   order; the first that breaks the form, or more pages than the list's
   Room, clears Fit and adds nothing more (the piece then goes by a bounce
   block). IRQL: any; the caller serializes on one list. */
typedef struct RdcuWsvcPageList {
    RDCU_WSVC_U32  *Pages;      /* device addresses of whole pages      */
    RDCU_WSVC_U32   Room;       /* entries of Pages                     */
    RDCU_WSVC_U32   Count;      /* entries made                         */
    RDCU_WSVC_U32   First;      /* the first byte's offset in its page  */
    RDCU_WSVC_U32   Fit;        /* the runs so far keep the form        */
} RDCU_WSVC_PAGE_LIST;

/* A list begun over Pages of Room entries: empty, fitting. IRQL: any. */
void RdcuWsvcPagesBegin(RDCU_WSVC_PAGE_LIST *L, RDCU_WSVC_U32 *Pages,
                        RDCU_WSVC_U32 Room);

/* One mapped run of `run` bytes at device address `pa`, `done` bytes into a
   piece of `piece` bytes. Returns 0 when the run cannot be mapped at all -
   no bytes, more than the piece has left, or an address range that wraps
   past 4 GB - and the piece fails; 1 otherwise, Fit and the list as the
   run leaves them. IRQL: any; the caller serializes on one list. */
int RdcuWsvcPagesAdd(RDCU_WSVC_PAGE_LIST *L, RDCU_WSVC_U32 pa,
                     RDCU_WSVC_U32 run, RDCU_WSVC_U32 done,
                     RDCU_WSVC_U32 piece);

/* A piece's room in bytes of its page list (record 0060, section 6.2): the
   pages the DMA adapter grants (one map register a page), held to the
   device's limits where the core stated them (RdcuDevInfo's SgMax and
   MaxTransfer, `haveInfo` set), each taken in whole pages, the product
   kept within 32 bits. IRQL: any; no lock held. */
RDCU_WSVC_U32 RdcuWsvcPieceRoom(RDCU_WSVC_U32 mapRegisters, int haveInfo,
                                RDCU_WSVC_U32 sgMax,
                                RDCU_WSVC_U32 maxTransfer);

/* A URB's USBD status from its transfer's callback (record 0060, section
   6.2): the engine's own code (the core's Core[1]); where that is success
   and the contract's status is not (an end the adapter made without the
   engine's code), the status mapped (RdcuWsvcStatusUsbd). IRQL: any. */
RDCU_WSVC_I32 RdcuWsvcUrbUsbd(RDCU_WSVC_I32 core1, RDCU_WSVC_I32 status);

/* A device's gate for the request path's calls of the core (record 0060,
   section 6.3; rdcu_hcd_io.c): Calls running, and Closing while the
   thread's service of the device may free its pipes. A call enters only
   while the gate is open; the thread closes it, then waits until Calls is
   0. IRQL: the caller holds the host's lock of the gate. */
typedef struct RdcuWsvcCallGate {
    RDCU_WSVC_U32   Calls;
    RDCU_WSVC_U32   Closing;
} RDCU_WSVC_CALL_GATE;

/* A call enters: 1 with Calls counted, 0 (nothing counted) while the gate
   is closed, the caller then holding its submit or owing its cancel. */
int RdcuWsvcCallEnter(RDCU_WSVC_CALL_GATE *G);

/* A call that entered leaves. */
void RdcuWsvcCallLeave(RDCU_WSVC_CALL_GATE *G);

/* The thread closes the gate; returns the calls still running, which it
   waits out before its service. */
RDCU_WSVC_U32 RdcuWsvcCallClose(RDCU_WSVC_CALL_GATE *G);

/* The thread's service done: the gate open again. */
void RdcuWsvcCallOpen(RDCU_WSVC_CALL_GATE *G);

/* An isochronous IN's packet in a bounce block (record 0060, section 6.2):
   its received bytes lie at its own offset, the transfer's Actual being
   the sum of the packets'. 1 with *at the packet's first byte from the
   piece's first byte, when its `actual` bytes from `offset` (the URB's
   buffer's) lie wholly inside the piece of `piece` bytes from
   `pieceStart`; 0 (nothing to copy) otherwise or when it received
   nothing. IRQL: any. */
int RdcuWsvcIsoSpan(RDCU_WSVC_U32 pieceStart, RDCU_WSVC_U32 piece,
                    RDCU_WSVC_U32 offset, RDCU_WSVC_U32 actual,
                    RDCU_WSVC_U32 *at);

/* ------------------------------------------------------------------ */
/* The live trace's sinks (rdcuxhci.sys's qemu flavour)               */
/* ------------------------------------------------------------------ */

#define RDCU_WSVC_DBG_PORT      0x00000001UL  /* the line to port 0xE9 */
#define RDCU_WSVC_DBG_DEBUGGER  0x00000002UL  /* the line to DbgPrint */

/* Where one finished trace line goes (design record 0060, step W6;
   question 1605). `port` is 1 when the image writes port 0xE9 itself (the
   qemu flavour, XHCI_DBG_E9), `vmm` 1 when the kernel is surely VMM
   (RdcuPlatIsVmm: 98 SE, ME, and Windows 95 and 3.x under rdc-winwdm's
   WINWDM.386). WINWDM.386 writes every DbgPrint line to port 0xE9 itself,
   so on VMM with the port written the debugger print is left out and
   each line is on the port once; on 98 SE and ME the debugger print goes
   to NTKERN's debugger output, which the guests' rigs do not read. On
   NT, or when the kernel is not sure, both, as the channel wrote them
   before (so under rdc-winwdm's WDMHOST.SYS, NT 3.1 to 4.0, whose
   DbgPrint writes the port too, a line is still there twice); without
   the port, the debugger alone. IRQL: any; pure, no lock. */
RDCU_WSVC_U32 RdcuWsvcDbgSinks(int port, int vmm);

#endif /* RDCU_WSVC_PURE_H */
