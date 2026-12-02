/*
 * rdcu_ehci_usbdi.h - what usbdi.c, WINUSB 1.4's Windows 2000 and XP URB
 * layer arrived as rdcuehci.sys's device layer (design record 0016), needs
 * of this driver and of the kit, in place of the headers it included in
 * WINUSB 1.4: its wdm.h, sdcard.h, usbvideo.h and usbaudio.h, and the XP kit's
 * usb.h and usbbusif.h, which the Windows 2000 DDK this image builds with
 * does not have (record 0016, section 4.2).
 *
 * Three parts:
 *   1. The kit: the 2000 DDK's usbdi.h and usbioctl.h, and the XP kit's
 *      definitions usbdi.c names that they lack, each value as WDK 7.1's
 *      inc\api\usb.h, usbioctl.h or inc\ddk\usbbusif.h gives it, as
 *      src/wdm/rdcu_hcd_urb.c declares the same for rdcuxhci.sys.
 *   2. The host WINUSB 1.4's usbdi.c was written for, by the names it calls:
 *      the worker (WdmRunInWorker), the names of driverless nodes
 *      (WdmNameDriverless, WdmNameUsbFunction), the mode, the detach hook,
 *      and the interim seam's worker wake and setting by their names.
 *   3. WINUSB 1.4's own class drivers' reset hooks, which usbdi.c's port reset
 *      calls around a device's reset: this image has no class driver of
 *      its own, so every device's NativeIf is 0, no interface is theirs,
 *      and each hook has nothing to do (record 0016, section 4.2).
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 */

#ifndef RDCU_EHCI_USBDI_H
#define RDCU_EHCI_USBDI_H

#include "rdcu_ehci.h"
#include <usbdi.h>
#include <usbioctl.h>
/* Which kernel, asked by fact (design record 0025, section 3): the device
   layer's ghost start and the root hub's drop ask it. */
#include "rdcuplat.h"

/* ------------------------------------------------------------------ */
/* 1. The kit                                                           */
/* ------------------------------------------------------------------ */

/* The URB functions XP adds (WDK 7.1 inc\api\usb.h): the two halves of
   RESET_PIPE, which XP's own name for RESET_PIPE is the third of, and the
   Microsoft OS feature descriptor request. */
#ifndef URB_FUNCTION_SYNC_RESET_PIPE_AND_CLEAR_STALL
#define URB_FUNCTION_SYNC_RESET_PIPE_AND_CLEAR_STALL    URB_FUNCTION_RESET_PIPE
#endif
#ifndef URB_FUNCTION_SYNC_RESET_PIPE
#define URB_FUNCTION_SYNC_RESET_PIPE                    0x0030
#endif
#ifndef URB_FUNCTION_SYNC_CLEAR_STALL
#define URB_FUNCTION_SYNC_CLEAR_STALL                   0x0031
#endif
#ifndef URB_FUNCTION_GET_MS_FEATURE_DESCRIPTOR
#define URB_FUNCTION_GET_MS_FEATURE_DESCRIPTOR          0x002A
#endif

/* struct _URB_OS_FEATURE_DESCRIPTOR_REQUEST (WDK 7.1 inc\api\usb.h), which
   the 2000 DDK's URB union does not hold: usbdi.c reads it through a cast
   of the URB. */
struct _URB_OS_FEATURE_DESCRIPTOR_REQUEST {
    struct _URB_HEADER Hdr;
    PVOID Reserved;
    ULONG Reserved0;
    ULONG TransferBufferLength;
    PVOID TransferBuffer;
    PMDL TransferBufferMDL;
    struct _URB *UrbLink;
    struct _URB_HCD_AREA hca;
    UCHAR Recipient:5;
    UCHAR Reserved1:3;
    UCHAR Reserved2;
    UCHAR InterfaceNumber;
    UCHAR MS_PageIndex;
    USHORT MS_FeatureDescriptorIndex;
    USHORT Reserved3;
};

/* WDK 7.1 inc\api\usb.h, lines 369 to 449: the URB statuses the 2000
   DDK lacks. */
#ifndef USBD_STATUS_NOT_ACCESSED
#define USBD_STATUS_NOT_ACCESSED            ((USBD_STATUS)0xC000000FL)
#endif
#ifndef USBD_STATUS_XACT_ERROR
#define USBD_STATUS_XACT_ERROR              ((USBD_STATUS)0xC0000011L)
#endif
#ifndef USBD_STATUS_BABBLE_DETECTED
#define USBD_STATUS_BABBLE_DETECTED         ((USBD_STATUS)0xC0000012L)
#endif
#ifndef USBD_STATUS_INAVLID_CONFIGURATION_DESCRIPTOR
#define USBD_STATUS_INAVLID_CONFIGURATION_DESCRIPTOR ((USBD_STATUS)0xC0000F00L)
#endif
#ifndef USBD_STATUS_INSUFFICIENT_RESOURCES
#define USBD_STATUS_INSUFFICIENT_RESOURCES  ((USBD_STATUS)0xC0001000L)
#endif
#ifndef USBD_STATUS_SET_CONFIG_FAILED
#define USBD_STATUS_SET_CONFIG_FAILED       ((USBD_STATUS)0xC0002000L)
#endif

/* The 2000 DDK's RemoveHeadList is a statement, not an expression (its
   ntddk.h); usbdi.c takes its value, as the XP kit's inline function
   gives it: the first entry, unlinked. IRQL: any; the caller holds what
   guards the list. */
static __inline PLIST_ENTRY RdcuEhciRemoveHeadList(PLIST_ENTRY Head)
{
    PLIST_ENTRY e = Head->Flink;

    RemoveEntryList(e);
    return e;
}
#undef RemoveHeadList
#define RemoveHeadList(Head)                RdcuEhciRemoveHeadList(Head)

/* The status of a cancelled URB: the system's own stack's, 0x00010000 on
   98 SE and ME (the 2000 DDK's usbdi.h value, no error bit) and
   0xC0010000 on 2000 and XP (WDK 7.1 inc\api\usb.h), as rdcuxhci.sys
   answers by default (RdcUsbCancelStatus 1, src/wdm/rdcu_hcd_ctl.c), set
   once at DriverEntry by the platform answer (rdcu_ehci_pnp.c; design
   record 0016, section 4.2; design record 0025, section 9.3). */
#undef USBD_STATUS_CANCELED
extern USBD_STATUS RdcuEhciCanceled;
#define USBD_STATUS_CANCELED                RdcuEhciCanceled

/*
 * The USBDI bus interface (WDK 7.1 inc\ddk\usbbusif.h), versions 0 and 1,
 * the ones usbdi.c serves: XP's usbstor.sys asks for version 1, no class
 * driver of 98 SE, ME or 2000 asks at all (gap-analysis/facts-ehci2.md,
 * F13). Every routine is __stdcall (USB_BUSIFFN); the sizes are those
 * src/wdm/rdcu_hcd_urb.c asserts, 0x20 and 0x24 bytes on x86.
 */
#define RDCU_EHCI_BUSIFFN __stdcall

typedef VOID (RDCU_EHCI_BUSIFFN *PUSB_BUSIFFN_GETUSBDI_VERSION)(PVOID, PUSBD_VERSION_INFORMATION, PULONG);
typedef NTSTATUS (RDCU_EHCI_BUSIFFN *PUSB_BUSIFFN_QUERY_BUS_TIME)(PVOID, PULONG);
typedef NTSTATUS (RDCU_EHCI_BUSIFFN *PUSB_BUSIFFN_SUBMIT_ISO_OUT_URB)(PVOID, PURB);
typedef NTSTATUS (RDCU_EHCI_BUSIFFN *PUSB_BUSIFFN_QUERY_BUS_INFORMATION)(PVOID, ULONG, PVOID, PULONG, PULONG);
typedef BOOLEAN (RDCU_EHCI_BUSIFFN *PUSB_BUSIFFN_IS_DEVICE_HIGH_SPEED)(PVOID);

typedef struct _USB_BUS_INTERFACE_USBDI_V0 {
    USHORT Size;
    USHORT Version;
    PVOID BusContext;
    PINTERFACE_REFERENCE InterfaceReference;
    PINTERFACE_DEREFERENCE InterfaceDereference;
    PUSB_BUSIFFN_GETUSBDI_VERSION GetUSBDIVersion;
    PUSB_BUSIFFN_QUERY_BUS_TIME QueryBusTime;
    PUSB_BUSIFFN_SUBMIT_ISO_OUT_URB SubmitIsoOutUrb;
    PUSB_BUSIFFN_QUERY_BUS_INFORMATION QueryBusInformation;
} USB_BUS_INTERFACE_USBDI_V0, *PUSB_BUS_INTERFACE_USBDI_V0;

typedef struct _USB_BUS_INTERFACE_USBDI_V1 {
    USHORT Size;
    USHORT Version;
    PVOID BusContext;
    PINTERFACE_REFERENCE InterfaceReference;
    PINTERFACE_DEREFERENCE InterfaceDereference;
    PUSB_BUSIFFN_GETUSBDI_VERSION GetUSBDIVersion;
    PUSB_BUSIFFN_QUERY_BUS_TIME QueryBusTime;
    PUSB_BUSIFFN_SUBMIT_ISO_OUT_URB SubmitIsoOutUrb;
    PUSB_BUSIFFN_QUERY_BUS_INFORMATION QueryBusInformation;
    PUSB_BUSIFFN_IS_DEVICE_HIGH_SPEED IsDeviceHighSpeed;
} USB_BUS_INTERFACE_USBDI_V1, *PUSB_BUS_INTERFACE_USBDI_V1;

OS_ASSERT(EhciUsbdiV0Size, sizeof(USB_BUS_INTERFACE_USBDI_V0) == 0x20);
OS_ASSERT(EhciUsbdiV1Size, sizeof(USB_BUS_INTERFACE_USBDI_V1) == 0x24);

/* QueryBusInformation's two levels (WDK 7.1 inc\ddk\usbbusif.h). */
typedef struct _USB_BUS_INFORMATION_LEVEL_0 {
    ULONG TotalBandwidth;
    ULONG ConsumedBandwidth;
} USB_BUS_INFORMATION_LEVEL_0, *PUSB_BUS_INFORMATION_LEVEL_0;

typedef struct _USB_BUS_INFORMATION_LEVEL_1 {
    ULONG TotalBandwidth;
    ULONG ConsumedBandwidth;
    ULONG ControllerNameLength;
    WCHAR ControllerNameUnicodeString[1];
} USB_BUS_INFORMATION_LEVEL_1, *PUSB_BUS_INFORMATION_LEVEL_1;

/* ------------------------------------------------------------------ */
/* 2. The host                                                          */
/* ------------------------------------------------------------------ */

/* Runs Fn(Arg) at PASSIVE_LEVEL holding the core's mutex, at once when the
   calling thread already holds it (rdcu_ehci_pnp.c; record 0016, section
   7). IRQL: PASSIVE_LEVEL; the caller may hold the core's mutex, no other
   lock. */
BOOLEAN WdmRunInWorker(void (*Fn)(void *), void *Arg);
void    WdmRunInWorkerRundown(void (*Fn)(void *), void *Arg);

/* A driverless node's name and usbccgp's functions' names, which WINUSB 1.4
   wrote into the registry: nothing here, since a driverless devnode shows
   the description IRP_MN_QUERY_DEVICE_TEXT gives and usbccgp is never on
   this driver's devnodes (record 0016, section 4.2). TRUE: done. */
#define WdmNameDriverless(Pdo, Name)                ((void)(Pdo), (void)(Name), TRUE)
#define WdmNameUsbFunction(Vid, Pid, If, Name)      ((void)(Vid), (void)(Pid), (void)(If), (void)(Name))

/* WINUSB 1.4's mode 2: every device but the hubs goes to Windows' drivers, the
   only mode of this driver, which drives no device class itself. */
#define UsbPdoMode      2UL

/* The detach hook usbdi.c sets: the tree's absence upcall
   (RdcuSvcDevAbsent) calls it for every device as it leaves, its row no
   longer live (rdcu_ehci_tree.c; record 0016, section 8; rdc-usb-core
   record 0056, step 9). */
extern void (*UsbDetachHook)(RDCU_EHCI_DEV *Dev);

/* The worker's wake and a setting, by the interim seam's names usbdi.c
   calls them by (its OsWakeWorker and OsGetConfig), which the host
   contract does not have: the worker's event, and a setting as this host
   last read it (rdc-usb-core record 0056, step 9). IRQL: <=
   DISPATCH_LEVEL; any lock may be held. */
#define OsWakeWorker()                  ((void)KeSetEvent(&RdcuEhciWorkerEvent, 0, FALSE))
#define OsGetConfig(Name, Default)      RdcuEhciOsSetting(Name, Default)

/* What the tree needs of a function usbdi.c made (appended to usbdi.c):
   its device and that device's attach, whether it is the whole device,
   and a whole device's composite split's function, NULL for a whole one.
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
struct _UD_FUNC;
RDCU_EHCI_DEV *UsbdiFuncDevice(struct _UD_FUNC *F, ULONG *Gen, BOOLEAN *Whole);

/* A function whose devnode is kept across its controller's stop, its
   device away since PnP stopped it (issue 0018; design record 0016,
   section 14); and its end when its START has waited the bound for it.
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
BOOLEAN UsbdiDormant(struct _UD_FUNC *F);
void    UsbdiDormantEnd(struct _UD_FUNC *F);
/* The user-mode door's two (design record 0020, sections 5.2 and 6.2): a
   device's open pipes, and the entry a forwarded descriptor request takes.
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
ULONG   UsbdiOpenPipes(RDCU_EHCI_DEV *Dev, UCHAR (*Out)[7], ULONG Max);
NTSTATUS UsbdiDoorControl(struct _UD_FUNC *F, PIRP Irp, PURB Urb);

/* rdcu_ehci_tree.c, for usbdi.c (issue 0018): a device's place, by its
   controller's PCI location and its port path (RdcuEhciSamePlace); and
   whether the devnode Pdo, a dormant function's, is under the parent
   devnode Dev would go under (RDCU_EHCI_PARENT_*). IRQL: PASSIVE_LEVEL;
   the core's mutex held. */
void    RdcuEhciPlaceOf(RDCU_EHCI_DEV *Dev, RDCU_EHCI_PLACE *Place);
int     RdcuEhciTreeParentCheck(PDEVICE_OBJECT Pdo, RDCU_EHCI_DEV *Dev);

/* usbdi.c's entries, as WINUSB 1.4's wdm.h declared them. */
void    UsbdiInit(void);
BOOLEAN UsbdiService(void);
struct _UD_FUNC *UsbdiNewFunc(void);
void    UsbdiBind(struct _UD_FUNC *F, PDEVICE_OBJECT Pdo);
BOOLEAN UsbdiWanted(struct _UD_FUNC *F);
void    UsbdiFreeFunc(struct _UD_FUNC *F);
NTSTATUS UsbdiQueryId(struct _UD_FUNC *F, PIRP Irp, BUS_QUERY_ID_TYPE Type);
NTSTATUS UsbdiQueryText(struct _UD_FUNC *F, PIRP Irp, DEVICE_TEXT_TYPE Type);
NTSTATUS UsbdiPnp(struct _UD_FUNC *F, PIRP Irp);
NTSTATUS UsbdiPower(struct _UD_FUNC *F, PIRP Irp);
NTSTATUS UsbdiInternal(struct _UD_FUNC *F, PIRP Irp);
const char *UsbClassName(UCHAR C, UCHAR S, UCHAR P);
WCHAR  *UsbClassDevice(WCHAR *P, const char *ClassName);
BOOLEAN UsbdiHasDevice(RDCU_EHCI_DEV *Dev);

/* ------------------------------------------------------------------ */
/* 3. WINUSB 1.4's own class drivers' reset hooks                            */
/* ------------------------------------------------------------------ */

#define HidResetInterfaces(Dev)         ((void)(Dev), 0UL)
#define MscResetInterfaces(Dev)         ((void)(Dev), 0UL)
#define RtsxUsbResetInterfaces(Dev)     ((void)(Dev), 0UL)
#define UvcResetInterfaces(Dev)         ((void)(Dev), 0UL)
#define AudioResetInterfaces(Dev)       ((void)(Dev), 0UL)
#define HidBeginDeviceReset(Dev)        ((void)(Dev))
#define MscBeginDeviceReset(Dev)        ((void)(Dev))
#define RtsxUsbBeginDeviceReset(Dev)    ((void)(Dev))
#define UvcBeginDeviceReset(Dev)        ((void)(Dev))
#define AudioBeginDeviceReset(Dev)      ((void)(Dev))
#define HidRestoreDevice(Dev)           ((void)(Dev), USB_OK)
#define MscRestoreDevice(Dev)           ((void)(Dev), USB_OK)
#define RtsxUsbRestoreDevice(Dev)       ((void)(Dev), USB_OK)
#define UvcRestoreDevice(Dev)           ((void)(Dev), USB_OK)
#define AudioRestoreDevice(Dev)         ((void)(Dev), USB_OK)
#define HidEndDeviceReset(Dev, R)       ((void)(Dev), (void)(R))
#define MscEndDeviceReset(Dev, R)       ((void)(Dev), (void)(R))
#define RtsxUsbEndDeviceReset(Dev, R)   ((void)(Dev), (void)(R))
#define UvcEndDeviceReset(Dev, R)       ((void)(Dev), (void)(R))
#define AudioEndDeviceReset(Dev, R)     ((void)(Dev), (void)(R))
#define CliBeginDeviceReset(Dev)        ((void)(Dev), TRUE)
#define CliEndDeviceReset(Dev, R)       ((void)(Dev), (void)(R))

#endif
