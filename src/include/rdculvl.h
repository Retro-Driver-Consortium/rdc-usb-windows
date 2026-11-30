/*
 * rdculvl.h - the one logging scale of every driver this project ships
 * (design record 0064, section 9.3): rdcuxhci.sys's RdcUsbLogVerbosity,
 * rdcuehci.sys's RdcUsbLogVerbosity for its EHCI, UHCI and OHCI
 * controllers, and rdcucm.sys's RdcUsbCmLogVerbosity. What each level
 * holds is decided here, in the two ladder tables, and nowhere else; the
 * drivers, the installer, the USB Tree and the host tests include this
 * file. Constants and one table, no DDK, Windows or core type. C89.
 *
 *   0  off
 *   1  normal, the default: the log, counters, port status change events
 *      and the snapshot's port register table
 *   2  diagnostic: adds kernel memory addresses, for maintainers
 *
 * A stored value is read on this scale as it is, a value above 2 as 2:
 * no value of an earlier scale exists (question 1638, the maintainers).
 */

#ifndef RDCULVL_H
#define RDCULVL_H

#define RDCU_LVL_OFF            0UL
#define RDCU_LVL_NORMAL         1UL
#define RDCU_LVL_DIAG           2UL
#define RDCU_LVL_MAX            2UL
#define RDCU_LVL_DEFAULT        RDCU_LVL_NORMAL
#define RDCU_LVL_LEVELS         3

/*
 * The table: for each level, the rung of the xHCI98 ladder rdcuxhci.sys's
 * core and rdcucm.sys's ring take (0 off, 1 counters, 2 the ring, 3 the
 * PORTSC table, 4 address records), and the shared layer's UsbDebugLevel
 * rdcuehci.sys's cores take (0 nothing, 1 errors, 2 information, 3 debug,
 * 4 trace). Change a level's content here alone.
 */
#define RDCU_LVL_TABLE_XHCI     { 0UL, 3UL, 4UL }
#define RDCU_LVL_TABLE_USB      { 0UL, 3UL, 4UL }

/* A stored value to a level: 0 to 2 as they are, above 2 as 2. */
#define RDCU_LVL_FROM_STORED(v) \
    ((unsigned long)(v) <= RDCU_LVL_MAX ? (unsigned long)(v) : RDCU_LVL_MAX)

/* An xHCI98 ladder rung, as a driver reports the one it applied, back to
 * a level: 0 to 0, 1 to 3 to 1, 4 to 2; above 4 out of range. */
#define RDCU_LVL_FROM_LADDER(r) \
    ((unsigned long)(r) == 0UL ? RDCU_LVL_OFF : \
     (unsigned long)(r) <= 3UL ? RDCU_LVL_NORMAL : \
     (unsigned long)(r) == 4UL ? RDCU_LVL_DIAG : (unsigned long)-1L)

#endif /* RDCULVL_H */
