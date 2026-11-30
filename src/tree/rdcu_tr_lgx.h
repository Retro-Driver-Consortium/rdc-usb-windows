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
void tr_lgx_text(TR_TEXT *t, const TR_LGX *x, const char *driver, int lines,
                 const char *sharedAt);

#endif /* RDCU_TR_LGX_H */
