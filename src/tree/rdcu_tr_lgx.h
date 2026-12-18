/*
 * rdcu_tr_lgx.h - the pure half of the USB Tree's reading of the log
 * export, IOCTL_RDCU_LOGX (src/include/rdculogx.h; design record 0064,
 * section 9.2), which rdcuxhci.sys and rdcuehci.sys answer on their
 * controller device: the image read as bytes, by the sizes it gives, and
 * the "Driver log" text made from it. No Windows call; tests/host's
 * test_trlgx links it under /Za. C89.
 */

#ifndef RDCU_TR_LGX_H
#define RDCU_TR_LGX_H

#include <stddef.h>
#include "rdcu_tr_core.h"
#include "../include/rdcu_sfr.h"

/* The first ask and the most the Tree asks for. */
#define TR_LGX_FIRST_BYTES      64UL
#define TR_LGX_ROOM_BYTES       4096UL  /* lines put between the two asks */
#define TR_LGX_MAX_BYTES        1048576UL

/* The entries the Tree reads; an image with more is read up to them. */
#define TR_LGX_MAX_ENTRIES      16

typedef struct _TR_LGXE {
    TR_U32 Kind;
    TR_U32 Instance;
    TR_U32 Version;
    TR_U32 Flags;               /* RDCU_LGX_S_*                              */
    TR_U32 Offset;
    TR_U32 Bytes;
    TR_U32 Epoch;
    TR_U32 First;
    TR_U32 Next;
    TR_U32 Lost;
    TR_U32 Units;
    int Inside;                 /* 1 when the section lies in the answer    */
} TR_LGXE;

typedef struct _TR_LGX {
    const unsigned char *Img;
    TR_U32 Total;               /* the header's TotalBytes                  */
    TR_U32 Flags;               /* RDCU_LGX_F_*                              */
    TR_U32 Contract;
    TR_U32 Core;
    TR_U32 ClockMs;
    TR_U32 Needed;              /* a whole answer's size                    */
    TR_U32 Mode;
    TR_U32 Entries;             /* as the header gives it                   */
    TR_U32 Read;                /* the entries read into E                  */
    TR_LGXE E[TR_LGX_MAX_ENTRIES];
} TR_LGX;

/*
 * An answer of n bytes (no more than the call returned): 1 a whole image,
 * x filled; -1 the header alone, flagged RDCU_LGX_F_HEADER_ONLY or giving
 * a total past n, x->Needed the size to ask (0 when the header gives
 * none); 0 not an image this tool reads: shorter than the header, another
 * magic or version, a header or entry size not the image's, a directory
 * outside the total, or a total below the header. A section outside the
 * answer is not refused: its entry reads Inside 0 and its text says so.
 */
int tr_lgx_parse(const unsigned char *b, size_t n, TR_LGX *x);

/* The size of the second ask after a header alone: Needed plus room for
 * lines put meanwhile, at most TR_LGX_MAX_BYTES; 0 when Needed is not
 * above the first ask. */
TR_U32 tr_lgx_second_ask(const TR_LGX *x);

/* The scale's level for an identity's applied ladder rung (word 6), as
 * src/include/rdculvl.h maps it; -1 for none or out of range. */
int tr_lgx_level(TR_U32 rung);

/* The core's name for an identity's word 0: "xHCI", "UHCI", "OHCI",
 * "EHCI"; "unknown" for another. */
const char *tr_lgx_core_name(TR_U32 core);

/*
 * The "Driver log" text from a parsed image: a heading with the driver's
 * name ("rdcuehci"), then for each section in the directory's order the
 * controller's identity, the export's counts, the nonzero counters by
 * their names, and each text or notes section's lines oldest first, with
 * what its flags say. With lines 0 the text and notes sections are left
 * out and a line says they are shown under `sharedAt`, the controller
 * whose item holds them (the text ring is the driver's, one for all its
 * controllers; question 1636); sharedAt NULL says only that. Sections of
 * a kind this tool does not read are counted, not shown.
 */
void tr_lgx_shared_text(TR_TEXT *t, const char *sharedAt);
/* Return 1 when a readable log body was rendered whole. */
int tr_lgx_text(TR_TEXT *t, const TR_LGX *x, const char *driver, int lines,
                 const char *sharedAt);

/*
 * The start-failure record, RdcUsbStartFailure (src/include/rdcu_sfr.h;
 * design record 0261), as the controller's driver key holds it: the
 * version 1 fields and the optional version 2 blocks.
 */
typedef struct _TR_SFR {
    TR_U32 Version;
    TR_U32 Driver;              /* RDCU_SFR_DRV_*                            */
    TR_U32 DriverVer;           /* a byte a field from the most significant  */
    TR_U32 Step;                /* RDCU_SFR_STEP_*                           */
    TR_U32 Status;
    TR_U32 Detail;
    TR_U32 Detail2;
    TR_U32 BarLow;
    TR_U32 BarHigh;
    TR_U32 BarLength;
    TR_U32 IntLevel;
    TR_U32 IntVector;
    TR_U32 Flags;               /* RDCU_SFR_F_*                              */
    TR_U32 Attempt;
    char Text[33];              /* the record's own text, NUL-terminated    */
    int HaveInit;
    TR_U32 InitIdentity[RDCU_SFR_ID_WORDS];
    TR_U32 InitWord[RDCU_SFR_STEP_WORDS];
    TR_U32 WaitedUs;
    TR_U32 InitValid;
    TR_U32 InitStep;
    int HavePortMap;
    TR_U32 UsbCapabilityCount;
    TR_U32 StoredCapabilityCount;
    TR_U32 SkippedProtocolCount;
    TR_U32 TrimmedProtocolCount;
    TR_U32 UsbCapabilityEvidence[RDCU_SFR_MAP_MAX];
    TR_U32 UsbCapabilityDetail[RDCU_SFR_MAP_MAX];
} TR_SFR;

/* A value of n bytes: 1 a record, s filled; 0 not one this tool reads
 * (shorter than version 1's, another magic, version 0, or a length word
 * below version 1's). */
int tr_sfr_parse(const unsigned char *b, size_t n, TR_SFR *s);

/* 1 when the record says the last start failed (any step but cleared). */
int tr_sfr_failed(const TR_SFR *s);

/* A step's words for the reader: "Windows gave the controller no
 * resources" and so on; NULL for a step this tool does not know, whose
 * record's own text is shown instead. */
const char *tr_sfr_step_words(TR_U32 step);

/* The record's lines under the heading "Start failure:", for the "Driver
 * log" item and the controller's details: the step, the status, the
 * step's codes where it has any, the register window and the interrupt
 * the start was given, the driver and its version, and the failed starts
 * counted. A cleared record says the last start succeeded. */
void tr_sfr_text(TR_TEXT *t, const TR_SFR *s);

#define TR_DRV_OTHER    0
#define TR_DRV_XHCI     1       /* rdcuxhci                                */
#define TR_DRV_EHCI     2       /* rdcuehci: EHCI, UHCI or OHCI            */

/* Design record 0261: an existing controller for a down node. */
int tr_down_controller_match(int controllerNode, const char *controllerKey,
                             int node, const char *nodeKey);

#define TR_COL_PROBLEM_DISABLED 22UL /* CM_PROB_DISABLED                     */

#define COL_LOG_TAIL    262144UL        /* of each Setup log (section 2.3) */

/* A nonzero offset means the collection says the log's start was left out. */
void tr_col_log_tail(TR_U32 size, TR_U32 sizeHigh, TR_U32 *offset,
                     TR_U32 *offsetHigh, TR_U32 *length);
int tr_col_log_read_ok(int readOk, TR_U32 expected, TR_U32 got);

/* Paths must already be made absolute by the caller. */
int tr_col_same_path(const char *dest, const char *source);

typedef enum {
    TR_COL_DISTINCT,
    TR_COL_ALIAS,
    TR_COL_UNVERIFIED
} TR_COL_IDENTITY;

int tr_col_can_overwrite(int existed, TR_COL_IDENTITY identity);

enum {
    TR_COL_LOG_NONE,
    TR_COL_LOG_BODY,
    TR_COL_LOG_REFERENCE
};
int tr_col_shared_log(int sharedWritten, int readOk);
/* Only a whole write can publish a shared body. A failed write is sticky. */
void tr_col_entry_written(int *allOk, int *sharedAt, int entrySharedAt,
                          int written, int cut);
/* After a supervised stop the supervisor owns the temporary output. */
int tr_col_snap_output_owned(int rc, int tracked);

enum {
    TR_COL_WALK_FAILED,
    TR_COL_WALK_COMPLETE,
    TR_COL_WALK_PARTIAL
};

int tr_col_walk_state(int count, int bad);

TR_U32 tr_col_wait_ms(TR_U32 elapsedMs, TR_U32 limitMs, TR_U32 stepMs);

/* The file at the root of the drive the system folder sysDir is on
 * ("C:\WINDOWS\system32" gives "C:\<name>"): 1 made; 0 where sysDir does
 * not begin with a drive letter, a colon and a backslash, or out is too
 * short. */
int tr_col_root_file(const char *sysDir, const char *name, char *out,
                     size_t cap);

enum {
    TR_COL_PART_HEAD,
    TR_COL_PART_CONTROLLERS,
    TR_COL_PART_SETUP,
    TR_COL_PART_REPORT,
    TR_COL_PART_END,
    TR_COL_PART_COUNT
};

/* Write the end line naming every incomplete part. Return 1 if all
 * parts were written whole. */
int tr_col_end(TR_TEXT *t, const int ok[TR_COL_PART_COUNT]);

#define TR_COL_HEADING_HEAD        "RDC USB Tree "
#define TR_COL_HEADING_CONTROLLERS_BARE "USB host controllers"
#define TR_COL_HEADING_CONTROLLERS TR_COL_HEADING_CONTROLLERS_BARE " ("
#define TR_COL_HEADING_SETUP       "Setup's log"
#define TR_COL_HEADING_TREE        "The device tree"
#define TR_COL_HEADING_END         "End of the report."

enum {
    TR_COL_SHAPE_OK,
    TR_COL_SHAPE_ORDER,
    TR_COL_SHAPE_END
};

/* Check the report's headings and final line. If logCount is given, count
 * occurrences of the caller's log marker even when the shape is wrong. */
int tr_col_shape(const char *text, const char *logMark, int *logCount);

/* Count driver log body openings in the USB host controllers part. */
int tr_col_log_bodies(const char *text);

#endif /* RDCU_TR_LGX_H */
