/*
 * rdcuclcb.h - the class binding of the contract form: which class glue a
 * function of a device the core presented goes to, and the absence, the
 * service and the tick of every glue registered, for a host of rdc-usb-core's
 * host contract (rdcuhost.h) over the seam host's twin (rdcuclch.h) and the
 * adapter's contract form (record 0008, section 19). It is the contract
 * form's place of the interim seam's class table (rdc-usb-core's usbclass.c:
 * UsbClassRegister and its walk over the interfaces), which a host of the
 * contract no longer has. It knows no device kind.
 *
 * DRAFT, as the contract is (draft 0.3). For the hosts of the twin
 * (rdcuclch.h; roadmap question 412). What the host does with it: a row of
 * each glue registered before its first controller starts
 * (RdcuClCbRegister); its RdcuSvcDevPresent calls RdcuClCbPresent, its
 * RdcuSvcDevAbsent returns RdcuClCbAbsent's ticket and its
 * RdcuSvcDevAbsentDone answers RdcuClCbAbsentDone; RdcuClCbService on its
 * work sequence, when RdcuSvcWakeWork asks among the rest, and RdcuClCbTick
 * at its tick. The port reset's three upcalls and RdcuSvcXferKept go to
 * the adapter as rdcuclch.h says.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#ifndef RDCUCLCB_H
#define RDCUCLCB_H

#include "rdcuclch.h"

/* A row's SubClass that matches every subclass of its Class. */
#define RDCUCL_CB_ANY           0x100UL

/* The most rows registered at once. */
#define RDCUCL_CB_ROWS_MAX      8UL

/* A glue's row. Attach is offered an interface at alternate 0 whose class
   (and subclass, unless RDCUCL_CB_ANY) the row names, with the end of the
   configuration, as the seam's class table offered it; RDCUCL_OK takes
   the interface. Leaving is told of a device's absence before the twin
   detaches its functions, so that the glue lets go of what it lists of
   the device before an entry of a core may wait inside its detach; Left
   after. Each entry may be NULL but Attach.
   Context: work (Attach, Leaving, Left: inside the presentation or the
   absence upcall; Service: the host's work sequence), deferred (Tick: the
   host's tick). Attach and Service may wait. */
typedef struct RdcuClCbRow {
    const char     *Name;
    ULONG           Class;          /* bInterfaceClass */
    ULONG           SubClass;       /* bInterfaceSubClass, or RDCUCL_CB_ANY */
    RDCUCL_STATUS (*Attach)(RDCU_HOST *host, RDCU_DEV *dev, const UCHAR *iface, const UCHAR *end);
    void          (*Leaving)(RDCU_DEV *dev);
    void          (*Left)(RDCU_DEV *dev);
    void          (*Service)(void);
    void          (*Tick)(void);
} RDCUCL_CB_ROW;

/* A row added after those registered; a row already registered is
   answered RDCUCL_OK and not added again. RDCUCL_E_PARAM: NULL, no Attach,
   or RDCUCL_CB_ROWS_MAX rows already. The row stays the caller's.
   Context: work, before the host's first controller starts. */
RDCUCL_STATUS RdcuClCbRegister(const RDCUCL_CB_ROW *row);

/* For the host's RdcuSvcDevPresent: every interface of the active
   configuration at alternate 0, in the order of the configuration, offered
   to the rows in the order registered, the first that answers RDCUCL_OK
   taking it. Once the device's absence has come inside an Attach (a cycle
   or a port reset it asked), nothing more is offered: the configuration is
   the core's no longer. A device no row takes is logged. RDCU_OK; a status
   of RdcuDevInfo when the device's information cannot be read.
   Context: work, inside the presentation upcall. May wait. */
RDCU_STATUS RdcuClCbPresent(RDCU_HOST *host, RDCU_DEV *dev);

/* For the host's RdcuSvcDevAbsent: each row's Leaving, the twin's absence
   (RdcuClChAbsent, every function of the device detached or its detach
   owed), each row's Left; the twin's ticket.
   Context: work, inside the absence upcall. May wait. */
RDCU_U32 RdcuClCbAbsent(RDCU_HOST *host, RDCU_DEV *dev);

/* For the host's RdcuSvcDevAbsentDone: the twin's RdcuClChAbsentDone.
   Context: any. Never waits. */
RDCU_BOOL RdcuClCbAbsentDone(RDCU_HOST *host, RDCU_U32 ticket);

/* Each row's Service, then each row's Tick, in the order registered.
   Context: RdcuClCbService work, the host's work sequence, may wait;
   RdcuClCbTick deferred, the host's tick. */
void RdcuClCbService(void);
void RdcuClCbTick(void);

#endif /* RDCUCLCB_H */
