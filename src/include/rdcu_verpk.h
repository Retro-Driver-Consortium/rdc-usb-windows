/*
 * rdcu_verpk.h - the package version as one word, a byte a field from
 * the most significant (1.2.3.4 is 0x01020304), for the query answers
 * that say which driver is running: rdcuxhci.sys's XHQ_O_DRIVER_VERSION
 * and rdcucm.sys's CM_Q_RM_DRIVER.
 *
 * Made at compile time from rdcu_version.h's XHCI_VER_CSV, the number the
 * version resources carry, so it cannot drift from them; rdcu_version.h
 * itself stays the #define lines every toolchain of the tree accepts (its
 * own header), which is why the packing lives here.
 *
 * The argument of XHCI_VER_PACK_ARGS is XHCI_VER_CSV in parentheses: the
 * argument is expanded before it is substituted, so the rescan meets
 * XHCI_VER_PACK4 followed by (a,b,c,d).
 */

#ifndef RDCU_VERPK_H
#define RDCU_VERPK_H

#include "rdcu_version.h"

#define XHCI_VER_PACK4(a, b, c, d)                                          \
    (((((ULONG)(a)) & 0xFFUL) << 24) | ((((ULONG)(b)) & 0xFFUL) << 16) |    \
     ((((ULONG)(c)) & 0xFFUL) << 8) | (((ULONG)(d)) & 0xFFUL))
#define XHCI_VER_PACK_ARGS(args) XHCI_VER_PACK4 args
#define XHCI_VER_PACKED XHCI_VER_PACK_ARGS((XHCI_VER_CSV))

#endif /* RDCU_VERPK_H */
