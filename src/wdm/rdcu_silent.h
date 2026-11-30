/*
 * rdcu_silent.h - the Windows 98 SE and ME silent install, the pure half.
 *
 * A device PDO answers SilentInstall TRUE in IRP_MN_QUERY_CAPABILITIES only
 * when the controller's gate (RdcUsbSilentInstall, a DWORD of exactly 1) is
 * on and an interface descriptor of its configuration matches an entry of
 * HKLM\System\CurrentControlSet\Services\USB\SilentClasses, read once per
 * controller start into XHCI_SILENT. Windows 98 SE and ME only; on NT the
 * bus reads neither and the table stays empty (rdcu_hcd_ctl.c,
 * hcdReadSilent).
 *
 * An entry is a 4-byte REG_BINARY, its name ignored: the control byte, then
 * bInterfaceClass, bInterfaceSubClass and bInterfaceProtocol. Control bits:
 * 0x80 the entry applies to a device the bus does not split, 0x40 to a
 * composite parent or function, 0x01 compare the subclass, 0x02 compare the
 * protocol; the class is always compared. An entry with neither 0x80 nor
 * 0x40, of another type or of another length is ignored and takes no slot;
 * past XHCI_SILENT_MAX a valid entry is dropped. Both are counted.
 *
 * The entries are kept as four UCHARs and every flag is tested as
 * (control & mask) != 0, so no flag reaches a BOOLEAN through a truncating
 * cast: packed into a ULONG, a (BOOLEAN) cast would keep the low byte - the
 * control byte itself, nonzero for an ignored 0x01 entry - or lose a bit
 * above it.
 *
 * DDK-free: part of the pure core. C89. IRQL: any.
 */

#ifndef RDCU_SILENT_H
#define RDCU_SILENT_H

#include "xhci_types.h"

/* The table's cap: five times the six entries of the SilentClasses lists
 * known, room for a list extended by hand, and a match over it costs at
 * most 32 comparisons an interface descriptor, once per PDO. An entry
 * dropped past it can only remove silence (the wizard comes), the safe
 * direction. */
#define XHCI_SILENT_MAX         32UL

/* REG_BINARY as ntddk.h numbers it; rdcu_hcd_ctl.c checks the two
 * agree. */
#define XHCI_SILENT_REG_BINARY  3UL

/* The control byte. */
#define XHCI_SILENT_CTL_SINGLE    0x80U  /* a device the bus does not split */
#define XHCI_SILENT_CTL_COMPOSITE 0x40U  /* a composite parent or function  */
#define XHCI_SILENT_CTL_SUBCLASS  0x01U  /* compare bInterfaceSubClass      */
#define XHCI_SILENT_CTL_PROTOCOL  0x02U  /* compare bInterfaceProtocol      */

/* XhciSilentAdd's outcome. */
#define XHCI_SILENT_KEPT        0UL
#define XHCI_SILENT_IGNORED     1UL
#define XHCI_SILENT_DROPPED     2UL

/* XhciSilentWalk's and XhciSilentPdo's reasons; the value is the silent.pdo
 * note's reason field (rdcu_hcd_pdo.c, hcdSilentDecide). */
#define XHCI_SILENT_NOMATCH     0UL
#define XHCI_SILENT_MATCH       1UL
#define XHCI_SILENT_MALFORMED   2UL
#define XHCI_SILENT_OFF         3UL  /* the gate is off                     */
#define XHCI_SILENT_EMPTY       4UL  /* no entries                          */
#define XHCI_SILENT_BARRED      5UL  /* presented UAS, or refused           */

typedef struct _XHCI_SILENT {
    UCHAR Entry[XHCI_SILENT_MAX][4];
    ULONG Count;                /* entries kept, the first Count of Entry */
    ULONG Ignored;              /* values of another type, length or no
                                 * 0x80/0x40 bit                          */
    ULONG Dropped;              /* valid entries past XHCI_SILENT_MAX     */
} XHCI_SILENT, *PXHCI_SILENT;

/* The gate's rule: 1 only when a DWORD was found and it is 1. */
ULONG XhciSilentGate(ULONG found, ULONG value);

/* Count, Ignored and Dropped to 0, and the entries cleared. */
VOID XhciSilentReset(PXHCI_SILENT table);

/* One registry value, as the query routine is handed it: kept, ignored or
 * dropped (XHCI_SILENT_KEPT / _IGNORED / _DROPPED), and counted. */
ULONG XhciSilentAdd(PXHCI_SILENT table, ULONG type, const UCHAR *data,
                    ULONG length);

/* The query's end: `ok` 0 (the query did not succeed) empties the table and
 * keeps Ignored and Dropped; nonzero keeps it as read. */
VOID XhciSilentEnd(PXHCI_SILENT table, ULONG ok);

/* The walk of a configuration descriptor: XHCI_SILENT_MATCH when it was
 * walked whole and any interface descriptor matched an entry that applies
 * to `composite` (0 or nonzero); XHCI_SILENT_NOMATCH, before any byte is
 * read, when `entries` is NULL or `count` 0; XHCI_SILENT_MALFORMED when
 * the header or any descriptor within wTotalLength is unsound, whatever
 * matched before: silence can leave a device unworking with nothing said,
 * so a configuration the bus cannot read whole is not given it. */
ULONG XhciSilentWalk(const UCHAR (*entries)[4], ULONG count,
                     const UCHAR *config, ULONG length, ULONG composite);

/* Exactly 1 when XhciSilentWalk is XHCI_SILENT_MATCH, else 0. */
ULONG XhciSilentMatch(const UCHAR (*entries)[4], ULONG count,
                      const UCHAR *config, ULONG length, ULONG composite);

/* A PDO's reason: XHCI_SILENT_OFF (gate 0), XHCI_SILENT_EMPTY (no entries),
 * XHCI_SILENT_BARRED (storageBarred nonzero, before any walk), else the
 * walk's. The PDO is silent for XHCI_SILENT_MATCH alone. A drive presented
 * UAS is barred because its Bulk-Only alternate would match the list's
 * storage entry, and where the UAS driver's INF is not installed it would
 * be installed silently with no driver. */
ULONG XhciSilentPdo(ULONG gate, const UCHAR (*entries)[4], ULONG count,
                    const UCHAR *config, ULONG length, ULONG composite,
                    ULONG storageBarred);

#endif /* RDCU_SILENT_H */
