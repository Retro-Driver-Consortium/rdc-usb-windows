/*
 * xhci_compat.h - the kit's parameter words IN and OUT for the files that
 * include this header (cm's), over the xHCI core's types
 * (rdc-usb-core's src/xhci/xhci_types.h). It left rdc-usb-core's
 * candidate/xhci98 for here with its design record 0051, step 5, its code
 * as the core held it.
 *
 * C89 only.
 */

#ifndef XHCI_COMPAT_H
#define XHCI_COMPAT_H

#include "xhci_types.h"

#ifndef IN
#define IN
#endif
#ifndef OUT
#define OUT
#endif

#endif /* XHCI_COMPAT_H */
