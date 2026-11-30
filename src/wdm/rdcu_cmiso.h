/*
 * rdcu_cmiso.h - the isolation statement rdcucm.sys gives rdcuxhci.sys:
 * that a USB4 port's PCIe tunnel path, closed by the connection manager
 * and read back closed, proves no function behind that tunnel can reach
 * host memory, which lets a contained controller's transfers complete
 * (without it, a surprise unplug of a dock whose xHCI runs under this
 * driver can leave a transfer pinned and stall Windows' removal). Shared by
 * both drivers; this file defines only the interface's shape and its GUID.
 *
 * rdcuxhci.sys asks IRP_MN_QUERY_INTERFACE for GUID_XHCI_CM_ISOLATION,
 * version XHCI_CM_ISO_VERSION, at its controller's start, of the object
 * IoAttachDeviceToDeviceStack returned. rdcucm.sys's kernel-attached child
 * filter on the controller's PDO answers it where it can bind the
 * controller to a USB4 port's PCIe tunnel. Isolated() then answers 1 only
 * while that tunnel's path is read back closed. Called at PASSIVE_LEVEL; no
 * lock held by the caller.
 *
 * The header compiles in both drivers' builds; the interface structure
 * is left out of the host build.
 */

#ifndef RDCU_CMISO_H
#define RDCU_CMISO_H

#include "xhci_types.h"

/* {E896A478-8996-4C97-A0DC-B410D295932A} */
#define XHCI_CM_ISO_GUID_DATA1  0xE896A478UL
#define XHCI_CM_ISO_GUID_DATA2  0x8996
#define XHCI_CM_ISO_GUID_DATA3  0x4C97
#define XHCI_CM_ISO_GUID_DATA4 \
    { 0xA0, 0xDC, 0xB4, 0x10, 0xD2, 0x95, 0x93, 0x2A }

#define XHCI_CM_ISO_VERSION     1

typedef ULONG (*XHCI_CM_ISO_ISOLATED)(PVOID Context);

#if !defined(XHCI_HOST_TEST)
/* The INTERFACE header (Size, Version, Context, InterfaceReference,
 * InterfaceDereference), then the one function. */
typedef struct _XHCI_CM_ISO_INTERFACE {
    INTERFACE Header;
    XHCI_CM_ISO_ISOLATED Isolated;
} XHCI_CM_ISO_INTERFACE, *PXHCI_CM_ISO_INTERFACE;
#endif

/* An initializer for a `static const GUID` of each driver's own. */
#define XHCI_CM_ISO_GUID_INIT \
    { XHCI_CM_ISO_GUID_DATA1, XHCI_CM_ISO_GUID_DATA2, \
      XHCI_CM_ISO_GUID_DATA3, XHCI_CM_ISO_GUID_DATA4 }

#endif /* RDCU_CMISO_H */
