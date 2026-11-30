/*
 * rdcu_usbd.c - the routines of this project's usbd.sys (design record 0024,
 * sections 3.1 and 4): descriptor parsing and the select-configuration URB,
 * for class drivers on Windows NT 3.1 to 4.0 and Windows 95, where the system
 * has no usbd.sys.
 *
 * Written from the kits' headers and Microsoft's reference pages. Where
 * neither says what happens, the choice is marked provisional: the reference
 * reading of section 12.1 decides it.
 *
 * No state, no lock, no request to a bus driver; everything is resident.
 */

#include "rdcu_usbd.h"

/*
 * The length of the whole descriptor at p, of `left` bytes, or 0 where the
 * walk must end: fewer than a header's two bytes, a length that does not
 * cover its own header (provisional for 1), or one that passes the end.
 *
 * IRQL: any at which p is resident; no lock held or needed.
 */
static RU_U32 ruWhole(const RU_U8 *p, RU_U32 left)
{
    if (left < 2 || p[0] < 2 || p[0] > left) {
        return 0;
    }
    return p[0];
}

/* IRQL: any at which cfg is resident; no lock held or needed. */
static RU_U32 ruTotal(const RU_U8 *cfg)
{
    return (RU_U32)cfg[RU_CFG_TOTAL_LENGTH] |
           ((RU_U32)cfg[RU_CFG_TOTAL_LENGTH + 1] << 8);
}

/* IRQL: any; no lock held or needed. */
static int ruWanted(RU_S32 want, RU_U8 have)
{
    return want == -1 || want == (RU_S32)have;
}

/*
 * The first descriptor of a type at or after StartPosition. A descriptor
 * that passes the buffer's end is not returned, since its caller would read
 * past it (provisional), and -1 is no type (provisional).
 *
 * IRQL: <= DISPATCH_LEVEL, the buffer resident; no lock held or needed.
 */
void *RU_API USBD_ParseDescriptors(void *DescriptorBuffer, RU_U32 TotalLength,
                                   void *StartPosition, RU_S32 DescriptorType)
{
    const RU_U8 *base = (const RU_U8 *)DescriptorBuffer;
    RU_UPTR at;
    RU_U32 left;
    RU_U32 len;

    if (DescriptorBuffer == NULL || StartPosition == NULL ||
        (RU_UPTR)StartPosition < (RU_UPTR)DescriptorBuffer) {
        return NULL;
    }
    /* A length that takes the buffer past the last address is no length. */
    if ((RU_UPTR)TotalLength > ~(RU_UPTR)0 - (RU_UPTR)DescriptorBuffer) {
        return NULL;
    }
    at = (RU_UPTR)StartPosition - (RU_UPTR)DescriptorBuffer;
    if (at > (RU_UPTR)TotalLength) {
        return NULL;
    }
    left = TotalLength - (RU_U32)at;
    while ((len = ruWhole(base + at, left)) != 0) {
        if ((RU_S32)base[at + 1] == DescriptorType) {
            return (void *)(base + at);
        }
        at += len;
        left -= len;
    }
    return NULL;
}

/*
 * The first interface descriptor at or after StartPosition that meets every
 * criterion. One too short to hold its fields is passed over (provisional).
 *
 * IRQL: <= DISPATCH_LEVEL, the descriptors resident; no lock held or needed.
 */
void *RU_API USBD_ParseConfigurationDescriptorEx(
    void *ConfigurationDescriptor, void *StartPosition, RU_S32 InterfaceNumber,
    RU_S32 AlternateSetting, RU_S32 InterfaceClass, RU_S32 InterfaceSubClass,
    RU_S32 InterfaceProtocol)
{
    RU_U32 total;
    RU_U8 *d;

    if (ConfigurationDescriptor == NULL) {
        return NULL;
    }
    total = ruTotal((const RU_U8 *)ConfigurationDescriptor);
    d = (RU_U8 *)StartPosition;
    for (;;) {
        d = (RU_U8 *)USBD_ParseDescriptors(ConfigurationDescriptor, total, d,
                                           RU_TYPE_INTERFACE);
        if (d == NULL) {
            return NULL;
        }
        if (d[0] >= RU_INTERFACE_BYTES &&
            ruWanted(InterfaceNumber, d[RU_IF_NUMBER]) &&
            ruWanted(AlternateSetting, d[RU_IF_ALTERNATE]) &&
            ruWanted(InterfaceClass, d[RU_IF_CLASS]) &&
            ruWanted(InterfaceSubClass, d[RU_IF_SUBCLASS]) &&
            ruWanted(InterfaceProtocol, d[RU_IF_PROTOCOL])) {
            return d;
        }
        d += d[0];
    }
}

/*
 * The older form. Its arguments are bytes, so the reference page's "-1" for
 * a value that is no criterion arrives as 0xFF (provisional).
 *
 * IRQL: <= DISPATCH_LEVEL, the descriptors resident; no lock held or needed.
 */
void *RU_API USBD_ParseConfigurationDescriptor(void *ConfigurationDescriptor,
                                               RU_U8 InterfaceNumber,
                                               RU_U8 AlternateSetting)
{
    return USBD_ParseConfigurationDescriptorEx(
        ConfigurationDescriptor, ConfigurationDescriptor,
        InterfaceNumber == 0xFF ? -1 : (RU_S32)InterfaceNumber,
        AlternateSetting == 0xFF ? -1 : (RU_S32)AlternateSetting, -1, -1, -1);
}

/*
 * The bytes from an interface descriptor to the next one, or to BufferEnd. A
 * malformed descriptor ends the count where it begins (provisional).
 *
 * IRQL: <= DISPATCH_LEVEL, the buffer resident; no lock held or needed.
 */
RU_U32 RU_API USBD_GetInterfaceLength(void *InterfaceDescriptor, void *BufferEnd)
{
    const RU_U8 *p = (const RU_U8 *)InterfaceDescriptor;
    RU_U32 left;
    RU_U32 total = 0;
    RU_U32 len;

    if (p == NULL || (RU_UPTR)BufferEnd <= (RU_UPTR)InterfaceDescriptor) {
        return 0;
    }
    left = (RU_U32)((RU_UPTR)BufferEnd - (RU_UPTR)InterfaceDescriptor);
    while ((len = ruWhole(p + total, left)) != 0) {
        if (total != 0 && p[total + 1] == RU_TYPE_INTERFACE) {
            break;
        }
        total += len;
        left -= len;
    }
    return total;
}

/*
 * A select-configuration URB for the interfaces of a list that ends with a
 * NULL descriptor; the caller frees it with ExFreePool. Length is exact, and
 * the bus driver walks by it, so the reserve after the last interface stays
 * out of it. Nothing of the list is judged here: the bus driver refuses what
 * it cannot select (record 0024, section 4, item 5).
 *
 * IRQL: <= DISPATCH_LEVEL, the list and the descriptors resident; no lock
 * held or needed.
 */
RU_SELECT *RU_API USBD_CreateConfigurationRequestEx(void *ConfigurationDescriptor,
                                                    RU_LIST *InterfaceList)
{
    RU_U32 bytes = RU_SELECT_BYTES;
    RU_U32 all;
    RU_U32 i;
    RU_U32 k;
    RU_U8 *raw;
    RU_SELECT *urb;
    RU_IFACE *info;
    const RU_U8 *d;

    if (ConfigurationDescriptor == NULL || InterfaceList == NULL) {
        return NULL;
    }
    for (i = 0; InterfaceList[i].InterfaceDescriptor != NULL; i++) {
        d = (const RU_U8 *)InterfaceList[i].InterfaceDescriptor;
        bytes += RU_IFACE_BYTES(d[RU_IF_ENDPOINTS]);
        if (bytes > RU_URB_LENGTH_MAX) {
            return NULL;
        }
    }
    all = bytes + RU_RESERVE_BYTES;
    raw = (RU_U8 *)RdcuUsbdAlloc(all);
    if (raw == NULL) {
        return NULL;
    }
    for (i = 0; i < all; i++) {
        raw[i] = 0;
    }
    urb = (RU_SELECT *)raw;
    urb->Length = (RU_U16)bytes;
    urb->Function = RU_URB_SELECT_CONFIGURATION;
    urb->ConfigurationDescriptor = ConfigurationDescriptor;
    info = &urb->Interface;
    for (i = 0; InterfaceList[i].InterfaceDescriptor != NULL; i++) {
        d = (const RU_U8 *)InterfaceList[i].InterfaceDescriptor;
        info->Length = (RU_U16)RU_IFACE_BYTES(d[RU_IF_ENDPOINTS]);
        info->InterfaceNumber = d[RU_IF_NUMBER];
        info->AlternateSetting = d[RU_IF_ALTERNATE];
        info->NumberOfPipes = d[RU_IF_ENDPOINTS];
        for (k = 0; k < info->NumberOfPipes; k++) {
            info->Pipes[k].MaximumTransferSize = RU_DEFAULT_MAXIMUM_TRANSFER_SIZE;
        }
        InterfaceList[i].Interface = info;
        info = (RU_IFACE *)((RU_U8 *)info + info->Length);
    }
    return urb;
}

/*
 * The next interface at alternate setting 0 whose number is not yet in
 * `seen`, added to it, or NULL; *from moves past it.
 *
 * IRQL: <= DISPATCH_LEVEL, the descriptors resident; no lock held or needed.
 */
static RU_U8 *ruNext(void *cfg, RU_U8 **from, RU_U8 *seen)
{
    RU_U8 *d;
    RU_U8 bit;

    for (;;) {
        d = (RU_U8 *)USBD_ParseConfigurationDescriptorEx(cfg, *from, -1, 0, -1,
                                                         -1, -1);
        if (d == NULL) {
            return NULL;
        }
        *from = d + d[0];
        bit = (RU_U8)(1 << (d[RU_IF_NUMBER] & 7));
        if (!(seen[d[RU_IF_NUMBER] >> 3] & bit)) {
            seen[d[RU_IF_NUMBER] >> 3] = (RU_U8)(seen[d[RU_IF_NUMBER] >> 3] | bit);
            return d;
        }
    }
}

/*
 * The older form: every interface of the configuration at alternate setting
 * 0, each number once, fewer than bNumInterfaces not refused (provisional).
 *
 * IRQL: <= DISPATCH_LEVEL, the descriptors resident; no lock held or needed.
 */
RU_SELECT *RU_API USBD_CreateConfigurationRequest(void *ConfigurationDescriptor,
                                                  RU_U16 *Siz)
{
    RU_U8 seen[32];
    RU_U8 *from;
    RU_LIST *list;
    RU_SELECT *urb;
    RU_U32 n;
    RU_U32 i;

    if (Siz != NULL) {
        *Siz = 0;
    }
    if (ConfigurationDescriptor == NULL) {
        return NULL;
    }
    for (i = 0; i < sizeof(seen); i++) {
        seen[i] = 0;
    }
    from = (RU_U8 *)ConfigurationDescriptor;
    n = 0;
    while (ruNext(ConfigurationDescriptor, &from, seen) != NULL) {
        n++;
    }
    list = (RU_LIST *)RdcuUsbdAlloc((n + 1) * (RU_U32)sizeof(RU_LIST));
    if (list == NULL) {
        return NULL;
    }
    for (i = 0; i < sizeof(seen); i++) {
        seen[i] = 0;
    }
    from = (RU_U8 *)ConfigurationDescriptor;
    for (i = 0; i < n; i++) {
        list[i].InterfaceDescriptor = ruNext(ConfigurationDescriptor, &from, seen);
        list[i].Interface = NULL;
    }
    list[n].InterfaceDescriptor = NULL;
    list[n].Interface = NULL;
    urb = USBD_CreateConfigurationRequestEx(ConfigurationDescriptor, list);
    RdcuUsbdFree(list);
    if (urb != NULL && Siz != NULL) {
        *Siz = urb->Length;
    }
    return urb;
}

/*
 * Two constants, Windows 98 SE's (question 682); the bus is not asked.
 *
 * IRQL: <= DISPATCH_LEVEL, the caller's memory resident; no lock held or
 * needed.
 */
void RU_API USBD_GetUSBDIVersion(RU_VERSION *VersionInformation)
{
    if (VersionInformation != NULL) {
        VersionInformation->USBDI_Version = RU_USBDI_VERSION;
        VersionInformation->Supported_USB_Version = RU_USB_VERSION;
    }
}

/*
 * Bits a frame for an endpoint's largest packet, worst-case stuffing: the
 * packet and the protocol overhead, 8 bits a byte, 7/6 for the stuffing; 0
 * for control and bulk (the reference page). The overheads: USB 2.0, table
 * 5-4 (full-speed isochronous, 9 bytes) and table 5-7 (full-speed interrupt,
 * 13 bytes). A low-speed bit takes eight full-speed bit times (provisional;
 * table 5-6's own low-speed overhead, 19 bytes, is not used).
 *
 * IRQL: any; no lock held or needed.
 */
RU_U32 RU_API USBD_CalculateUsbBandwidth(RU_U32 MaxPacketSize, RU_U8 EndpointType,
                                         RU_U8 LowSpeed)
{
    RU_U32 bits;

    if (EndpointType == RU_PIPE_ISOCHRONOUS) {
        bits = MaxPacketSize + 9;
    } else if (EndpointType == RU_PIPE_INTERRUPT) {
        bits = MaxPacketSize + 13;
    } else {
        return 0;
    }
    bits = bits * 8 * 7 / 6;
    return LowSpeed ? bits * 8 : bits;
}

/*
 * Windows' own writes to a debugging log; there is none here.
 *
 * IRQL: any; no lock held or needed.
 */
void RU_API USBD_Debug_LogEntry(char *Name, RU_U32 Info1, RU_U32 Info2,
                                RU_U32 Info3)
{
    (void)Name;
    (void)Info1;
    (void)Info2;
    (void)Info3;
}
