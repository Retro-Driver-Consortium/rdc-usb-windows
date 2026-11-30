/*
 * rdcu_msg4.h - Windows mode-4 policy and resource/record layouts.
 * Neutral helpers and state are declared by the included core header
 * xhci_msg4.h (core record 0082, M1).
 */

#ifndef RDCU_MSG4_H
#define RDCU_MSG4_H

#include "xhci_types.h"
#include <xhci_msg4.h>

/* ------------------------------------------------------------------ */
/* The decision (section 4.5.2)                                        */
/* ------------------------------------------------------------------ */


/* The system, in the three classes mode 4 tells apart. */
#define XHCI_MSG4_SYS_9X                0UL     /* 98 SE, ME: none, 4 as 0 */
#define XHCI_MSG4_SYS_NT5               1UL     /* 2000, XP, XP x64: msi4nt */
#define XHCI_MSG4_SYS_NT6               2UL     /* Vista and later: none   */

/* XhciMsiStrategy: where the vector comes from on NT 5. No value ever
 * turns into the other (owner). */
#define XHCI_MSG4_STRATEGY_CLAIM        0UL     /* a free ISA IRQ claimed  */
#define XHCI_MSG4_STRATEGY_BORROW       1UL     /* the controller's line   */

/* XhciMsiPools (owner): which pools a claim may take its
 * interrupt from, under strategy 0, on 32-bit 2000 and XP only. */
#define XHCI_MSG4_POOLS_ISA             0UL     /* the ISA IRQs, default   */
#define XHCI_MSG4_POOLS_HIGH            1UL     /* I/O APIC inputs above 23 */
#define XHCI_MSG4_POOLS_BOTH            2UL     /* both, the ISA IRQs first */

/* The upper inputs' range (msi4nt api.md, "What a client can set"). */
#define XHCI_MSG4_HIGH_FIRST            24UL
#define XHCI_MSG4_HIGH_LAST             255UL
#define XHCI_MSG4_BUDGET_MAX            32UL

/* XhciMsiShare (the owner): the most controllers on one
 * claimed IRQ - 1 no sharing, 2 to 16 that many; absent is 8, sharing on
 * by default. */


/*
 * The decision's inputs. Each value as read, XHCI_MSG4_NOT_FOUND when
 * absent (an absent value is its default, 0). `PoolsOffered` is 0 where
 * the upper pool is not offered (the amd64 image: XP x64, owner), so the
 * pool values are taken as their defaults there;
 * `Quarantined` that the image's refusal table holds this function (or
 * its latch is set).
 */
typedef struct _XHCI_MSG4_IN {
    ULONG System;           /* XHCI_MSG4_SYS_*                              */
    ULONG Quarantined;
    ULONG Avoided;          /* XhciMsiAvoid applies                         */
    ULONG Strategy;
    ULONG IsaIrq;
    ULONG PoolsOffered;
    ULONG Pools;
    ULONG InputFirst;
    ULONG InputLast;
    ULONG Budget;
    ULONG HaveInterrupt;    /* an interrupt resource was given              */
    ULONG Message;          /* and it is a message one                      */
    ULONG PinStatus;        /* XHCI_POLL_PIN_*                              */
    ULONG Pin;
} XHCI_MSG4_IN, *PXHCI_MSG4_IN;

/* What a claim would be asked for, from the same values once valid. */
typedef struct _XHCI_MSG4_CLAIM {
    ULONG Strategy;         /* 0 or 1                                       */
    ULONG Irq;              /* forced IRQ or input, 0 the library's choice  */
    ULONG Pools;            /* XHCI_MSG4_POOLS_*                            */
    ULONG LibPools;         /* the library's Pools: 1 ISA, 2 HIGH, 3 both   */
    ULONG HighFirst;        /* 0 and 0: the library's 24..255               */
    ULONG HighLast;
    ULONG Budget;           /* 0: the library's 16                          */
} XHCI_MSG4_CLAIM, *PXHCI_MSG4_CLAIM;

/*
 * The mode-4 decision (section 4.5.2's first table), the first row that
 * applies: any system but NT 5 22; the refusal table 27; XhciMsiAvoid 24; on
 * NT 5 a strategy, pool, range, budget or forced IRQ outside its set 30;
 * strategy 1 with no line to borrow (no interrupt resource, a message
 * resource, or the pin read 0) 23; otherwise XHCI_POLL_DELIVERY_MESSAGE
 * (5) with reason 21. NONE is 0. `claim` (may be NULL) receives the claim's settings when the
 * answer is a message on NT 5.
 */
ULONG XhciMsg4Decide(const XHCI_MSG4_IN *in, PXHCI_MSG4_CLAIM claim,
                     PULONG reason);



/* ------------------------------------------------------------------ */
/* The veto's resource-map walk (section 4.5.3, strategy 1)            */
/* ------------------------------------------------------------------ */

/* The layout the walk reads, the DDK's (hcd_msgnt.c asserts each against
 * the DDK it is built with): CM_RESOURCE_LIST's Count, then its full
 * descriptors from offset 4; a full descriptor's InterfaceType,
 * BusNumber, Version, Revision and Count, its partial descriptors from
 * offset 16; a partial descriptor's Type at 0, its interrupt Vector at 8,
 * a device-specific descriptor's DataSize at 4 with that many bytes after
 * the descriptor. A partial descriptor is 16 bytes on x86 and 20 on amd64,
 * the caller's to say: the registry holds the writing kernel's layout. */
#define XHCI_MSG4_RL_HEADER             4UL
#define XHCI_MSG4_FULL_HEADER           16UL
#define XHCI_MSG4_FULL_COUNT            12UL
#define XHCI_MSG4_PD_TYPE               0UL
#define XHCI_MSG4_PD_VECTOR             8UL
#define XHCI_MSG4_PD_DATASIZE           4UL
#define XHCI_MSG4_TYPE_INTERRUPT        2UL     /* CmResourceTypeInterrupt  */
#define XHCI_MSG4_TYPE_DEVSPECIFIC      5UL     /* ...DeviceSpecific        */
/* Bounds no PnP list comes near: a list beyond them is malformed. */
#define XHCI_MSG4_MAX_FULL              64UL
#define XHCI_MSG4_MAX_PARTIAL           256UL

/* XhciMsg4ShareScan's answers. */
#define XHCI_MSG4_SHARE_NONE            0UL     /* no interrupt on it       */
#define XHCI_MSG4_SHARE_FOUND           1UL     /* an interrupt on it       */
#define XHCI_MSG4_SHARE_MALFORMED       2UL     /* the walk could not finish */

/*
 * One list, `length` bytes of it, its partial descriptors `pdSize` bytes
 * each (16 or 20; anything else is malformed): FOUND when an interrupt
 * descriptor's Vector is `vector`, else NONE, or MALFORMED when a count
 * or a size would run past `length` or past the bounds above. Interrupt
 * descriptors seen are added to *interrupts. Reads only. IRQL: any.
 */
ULONG XhciMsg4ShareScan(const UCHAR *data, ULONG length, ULONG pdSize,
                        ULONG vector, PULONG interrupts);

/*
 * Whether `name` (`chars` WCHARs, no terminator needed) is `own` followed
 * by ".Translated": the controller's own entry in the map. And whether it
 * ends in ".Translated" at all. IRQL: any.
 */
ULONG XhciMsg4NameIsOwn(const USHORT *name, ULONG chars, const USHORT *own,
                        ULONG ownChars);
ULONG XhciMsg4NameIsTranslated(const USHORT *name, ULONG chars);



/* ------------------------------------------------------------------ */
/* A refused start's record, XhciMode4Refusal (section 4.5.20)         */
/* ------------------------------------------------------------------ */

/* REG_BINARY in the controller's driver key: XHCI_M4REC_WORDS
 * little-endian ULONGs. XHCITR's tr_snap.c reads the same layout. */
#define XHCI_M4REC_MAGIC                0x46523458UL    /* "X4RF"          */
#define XHCI_M4REC_VERSION              1UL
#define XHCI_M4REC_WORDS                55UL
#define XHCI_M4REC_BYTES                (XHCI_M4REC_WORDS * 4UL)
#define XHCI_M4REC_AT_STATE             2UL
#define XHCI_M4REC_AT_POLL              10UL    /* IntrModeRead..IntrPin  */
#define XHCI_M4REC_POLL_WORDS           6UL
#define XHCI_M4REC_AT_CONNECT           16UL    /* MsiConnectStatus       */
#define XHCI_M4REC_AT_MSG4              17UL    /* Msg4Strategy..         */
#define XHCI_M4REC_MSG4_WORDS           38UL

/* Word 2. */
#define XHCI_M4REC_CLEARED              0UL     /* by a later start       */
#define XHCI_M4REC_REFUSED              1UL

/* What a value read holds (XhciMsg4RecordState). */
#define XHCI_M4REC_ABSENT               0UL
#define XHCI_M4REC_IS_CLEARED           1UL
#define XHCI_M4REC_IS_REFUSED           2UL
#define XHCI_M4REC_FOREIGN              3UL     /* not a record read here */

typedef struct _XHCI_M4REC_IN {
    ULONG State;            /* XHCI_M4REC_CLEARED or _REFUSED              */
    ULONG TimeLo;           /* the system time, as KeQuerySystemTime       */
    ULONG TimeHi;
    ULONG Status;           /* the start's NTSTATUS                        */
    ULONG System;           /* XHCI_MSG4_SYS_*                             */
    ULONG Flavour;          /* XHCI_SNAPSHOT_FLAVOUR_*                     */
    ULONG DriverVersion;    /* XHCI_VER_PACKED                             */
    ULONG Location;         /* bit 31 known, bits 15:0 XhciMsg4Bdf         */
    const ULONG *Poll;      /* XHCI_M4REC_POLL_WORDS counter words         */
    ULONG ConnectStatus;    /* MsiConnectStatus                            */
    const ULONG *Msg4;      /* XHCI_M4REC_MSG4_WORDS counter words         */
} XHCI_M4REC_IN;

/* 1 when a start is one mode 4 refused: it failed, no delivery stands,
 * and its reason is one of mode 4's refusals (22 to 27, 30, 31, 33, 34). */
ULONG XhciMsg4IsStartRefusal(ULONG failed, ULONG delivery, ULONG reason);

/* The record into words[XHCI_M4REC_WORDS]. A cleared record keeps the
 * header (words 0 to 4, 6 and 7) and is 0 elsewhere, whatever `in`
 * carries. */
VOID XhciMsg4RecordBuild(const XHCI_M4REC_IN *in, PULONG words);

/* What a value holds: `present` 0 is ABSENT; a value not REG_BINARY
 * (`binary` 0), shorter than the record, of another magic or version, or
 * of an unknown state is FOREIGN. */
ULONG XhciMsg4RecordState(ULONG present, ULONG binary, const UCHAR *data,
                          ULONG length);

#endif /* RDCU_MSG4_H */
