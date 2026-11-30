/*
 * rdculogx.h - the log export's request, IOCTL_RDCU_LOGX, answered by the
 * controller device of rdcuxhci.sys (\\.\RDCUXHC<k> on NT, \\.\HCD<n> on 98
 * SE and ME) and of rdcuehci.sys (\\.\RDCUEHC<k> on NT, \\.\HCD<n> on 98 SE
 * and ME) alike (design record 0064; rdc-usb-core's design record 0060,
 * section 8, question 1182). Shared byte for byte by both drivers'
 * doors (rdcu_lgx.c), the programs that read it and the host tests, so
 * it uses no DDK, Windows or core type: constants only.
 *
 * The answer is rdc-usb-core's export image (its rdcuhost.h,
 * RdcuLogExport: a header, a directory of sections, the sections), passed
 * unchanged. Every number in it is a little-endian 32-bit word at a
 * 4-aligned offset; a reader takes bytes, never a structure overlay, walks
 * by the sizes the image gives and passes over a kind it does not know.
 * The image's own values a reader needs are restated below (RDCU_LGX_H_*,
 * _E_*, _K_*, _F_* and _S_*); rdcu_lgx.c holds each to rdcuhost.h's at
 * compile time.
 */

#ifndef RDCULOGX_H
#define RDCULOGX_H

/*
 * CTL_CODE(FILE_DEVICE_UNKNOWN 0x22, 0xA4C, METHOD_BUFFERED,
 * FILE_ANY_ACCESS): the next function after rdcu_qry.h's XHR_IOCTL
 * (0xA4B). Opened with no access rights; a standard user may read.
 *
 * Input, optional: none asks the newest records that fit; otherwise
 * RDCU_LGX_IN_BYTES, then RDCU_LGX_CUR_BYTES per cursor, exactly:
 *   word 0  RDCU_LGX_IN_VERSION
 *   word 1  the mode: RDCU_LGX_NEWEST, _FROM_CURSORS or _FROM_OLDEST
 *   word 2  the cursors that follow, at most RDCU_LGX_CUR_MAX
 *   word 3  0
 *   then each cursor: an earlier answer's entry's Kind, Instance, Epoch
 *   and Next, as four words. Cursors are read in the mode
 *   RDCU_LGX_FROM_CURSORS alone and passed over in the others.
 * Any other input: STATUS_INVALID_PARAMETER, nothing written.
 *
 * Output:
 *   - output buffer < RDCU_LGX_OUT_MIN: STATUS_BUFFER_TOO_SMALL, nothing;
 *   - output buffer short of the header and the whole directory:
 *     STATUS_SUCCESS with the header alone, its flag RDCU_LGX_F_HEADER_ONLY
 *     set and its word NeededBytes the size of a whole answer;
 *   - otherwise STATUS_SUCCESS, the image, its sections shortened or left
 *     out for the room given where RDCU_LGX_F_CUT_BY_MAX says so.
 *   - a cursor the export refuses (one naming no text section of the
 *     answer, or one section twice): STATUS_INVALID_PARAMETER;
 *   - the controller's core giving no part of the export:
 *     STATUS_NOT_SUPPORTED.
 * Every answer covers this controller alone, as instance RDCU_LGX_INSTANCE,
 * with the text ring of the driver image when it has one (rdcuehci.sys;
 * rdcuxhci.sys has none, RDCU_LGX_F_NO_TEXT_RING). A driver from before it
 * answers STATUS_INVALID_DEVICE_REQUEST.
 */
#define RDCU_LGX_IOCTL          0x00222930UL

#define RDCU_LGX_IN_VERSION     1UL
#define RDCU_LGX_IN_BYTES       16UL
#define RDCU_LGX_IN_O_VERSION   0UL
#define RDCU_LGX_IN_O_MODE      4UL
#define RDCU_LGX_IN_O_CURSORS   8UL
#define RDCU_LGX_IN_O_ZERO      12UL
#define RDCU_LGX_CUR_BYTES      16UL
#define RDCU_LGX_CUR_MAX        2UL     /* the text ring's and the notes' */

#define RDCU_LGX_NEWEST         0UL
#define RDCU_LGX_FROM_CURSORS   1UL
#define RDCU_LGX_FROM_OLDEST    2UL

#define RDCU_LGX_INSTANCE       0UL
#define RDCU_LGX_OUT_MIN        64UL    /* the image's header */

/* The image (rdc-usb-core's rdcuhost.h, RDCU_LOG_*): the header's words. */
#define RDCU_LGX_MAGIC          0x584C4452UL    /* the bytes "RDLX" */
#define RDCU_LGX_VERSION        1UL
#define RDCU_LGX_H_MAGIC        0
#define RDCU_LGX_H_VERSION      1
#define RDCU_LGX_H_HEADER_BYTES 2
#define RDCU_LGX_H_TOTAL_BYTES  3
#define RDCU_LGX_H_FLAGS        4
#define RDCU_LGX_H_ENTRY_BYTES  5
#define RDCU_LGX_H_ENTRIES      6
#define RDCU_LGX_H_ENTRIES_AT   7
#define RDCU_LGX_H_CONTRACT     8
#define RDCU_LGX_H_CORE         9
#define RDCU_LGX_H_CLOCK_MS     10
#define RDCU_LGX_H_NEEDED_BYTES 11
#define RDCU_LGX_H_MODE         12

#define RDCU_LGX_F_HEADER_ONLY  0x00000001UL
#define RDCU_LGX_F_NO_TEXT_RING 0x00000002UL
#define RDCU_LGX_F_CUT_BY_MAX   0x00000004UL

/* A directory entry's words. */
#define RDCU_LGX_E_KIND         0
#define RDCU_LGX_E_INSTANCE     1
#define RDCU_LGX_E_VERSION      2
#define RDCU_LGX_E_FLAGS        3
#define RDCU_LGX_E_OFFSET       4
#define RDCU_LGX_E_BYTES        5
#define RDCU_LGX_E_EPOCH        6
#define RDCU_LGX_E_FIRST        7
#define RDCU_LGX_E_NEXT         8
#define RDCU_LGX_E_LOST         9
#define RDCU_LGX_E_UNITS        10

/* A section's kind. */
#define RDCU_LGX_K_TEXT         1UL     /* whole LF-ended lines, oldest first */
#define RDCU_LGX_K_COUNTS       2UL     /* the export's own counts */
#define RDCU_LGX_K_CTL_IDENT    3UL
#define RDCU_LGX_K_XHCI_NOTES   4UL     /* whole LF-ended lines, oldest first */
#define RDCU_LGX_K_XHCI_STATE   5UL
#define RDCU_LGX_K_XHCI_COUNTERS 6UL

/* A section's flags. */
#define RDCU_LGX_S_CUT          0x00000001UL
#define RDCU_LGX_S_CUT_BY_MAX   0x00000002UL
#define RDCU_LGX_S_OFF          0x00000004UL
#define RDCU_LGX_S_BUSY         0x00000008UL
#define RDCU_LGX_S_EMITTED      0x00000010UL
#define RDCU_LGX_S_RESTARTED    0x00000020UL
#define RDCU_LGX_S_CLEARED      0x00000040UL
#define RDCU_LGX_S_FUTURE       0x00000080UL

#endif /* RDCULOGX_H */
