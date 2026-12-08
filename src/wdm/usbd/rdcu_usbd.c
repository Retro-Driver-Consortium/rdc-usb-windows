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

/*
 * Windows 7's four (design record 0024, section 3.4). Each answers as
 * Windows 7's x86 usbd.sys answers, its quirks kept and named there: the
 * record's table is what Windows 7's own file did under the host comparison
 * of section 11.1, and tests/host/usbd_w7_vectors.h holds the cases, the same
 * file as rdc-winwdm's (its record 0089, section 3b), which must stay
 * identical.
 */

/*
 * Windows 7's file answers STATUS_NOT_SUPPORTED and leaves CurrentFrame as
 * it was; so does this one.
 *
 * IRQL: any; no lock held or needed.
 */
RU_U32 RU_API USBD_QueryBusTime(void *RootHubPdo, RU_U32 *CurrentFrame)
{
    (void)RootHubPdo;
    (void)CurrentFrame;
    return RU_STATUS_NOT_SUPPORTED;
}

/*
 * The value KeyNameString names under Handle: KeyValueFullInformation into a
 * paged buffer of 0x18 + KeyNameStringLength + DataLength bytes, then
 * DataLength bytes from the information's DataOffset into Data, whatever the
 * value's own length. Kept from Windows 7: a sum that wraps answers
 * STATUS_INTEGER_OVERFLOW; a buffer the pool refuses answers STATUS_SUCCESS
 * with Data untouched; the query's status is tested as a signed number, so
 * success and an informational status copy, a warning or an error does not.
 *
 * IRQL: PASSIVE_LEVEL; no lock held.
 */
RU_U32 RU_API USBD_GetRegistryKeyValue(void *Handle, RU_U16 *KeyNameString,
                                       RU_U32 KeyNameStringLength, void *Data,
                                       RU_U32 DataLength)
{
    RU_U32 bytes = RU_FULL_INFO_BYTES + KeyNameStringLength;
    RU_U32 got = 0;
    RU_U32 status;
    RU_U32 from;
    RU_U32 i;
    RU_U8 *info;

    if (bytes < KeyNameStringLength) {
        return RU_STATUS_INTEGER_OVERFLOW;
    }
    if (bytes + DataLength < bytes) {
        return RU_STATUS_INTEGER_OVERFLOW;
    }
    bytes += DataLength;
    info = (RU_U8 *)RdcuUsbdAllocPaged(bytes);
    if (info == NULL) {
        return RU_STATUS_SUCCESS;
    }
    status = RdcuUsbdQueryFull(Handle, KeyNameString, info, bytes, &got);
    if ((RU_S32)status >= 0) {
        from = (RU_U32)info[RU_FULL_INFO_DATA_OFFSET] |
               ((RU_U32)info[RU_FULL_INFO_DATA_OFFSET + 1] << 8) |
               ((RU_U32)info[RU_FULL_INFO_DATA_OFFSET + 2] << 16) |
               ((RU_U32)info[RU_FULL_INFO_DATA_OFFSET + 3] << 24);
        for (i = 0; i < DataLength; i++) {
            ((RU_U8 *)Data)[i] = info[from + i];
        }
    }
    RdcuUsbdFree(info);
    return status;
}

/*
 * The value KeyName names under the device's driver key (Windows 7 opens
 * PLUGPLAY_REGKEY_DRIVER, not the device key): the open's status where it
 * fails, else USBD_GetRegistryKeyValue's.
 *
 * IRQL: PASSIVE_LEVEL; no lock held.
 */
RU_U32 RU_API USBD_GetPdoRegistryParameter(void *PhysicalDeviceObject,
                                           void *Parameter,
                                           RU_U32 ParameterLength,
                                           RU_U16 *KeyName,
                                           RU_U32 KeyNameLength)
{
    void *key = NULL;
    RU_U32 status = RdcuUsbdOpenDriverKey(PhysicalDeviceObject, &key);

    if ((RU_S32)status < 0) {
        return status;
    }
    status = USBD_GetRegistryKeyValue(key, KeyName, KeyNameLength, Parameter,
                                      ParameterLength);
    RdcuUsbdCloseKey(key);
    return status;
}

/* What the walk of levels 2 and 3 keeps of the interface it is in: 0x204
 * bytes from the pool, as Windows 7's file takes. */
typedef struct RU_VSTATE {
    RU_U8 Number;               /* the interface number now */
    RU_U8 Alternate;            /* its alternate setting now */
    RU_U8 AlternateSeen[256];   /* the settings of that number seen */
    RU_U8 EndpointSeen[256];    /* the endpoint addresses of the setting */
    RU_U8 EndpointsWanted;      /* bNumEndpoints of the setting */
    RU_U8 EndpointsSeen;        /* its endpoints counted, modulo 256 */
} RU_VSTATE;

/* IRQL: any; no lock held or needed. */
static void ruZero(RU_U8 *p, RU_U32 n)
{
    while (n-- != 0) {
        *p++ = 0;
    }
}

/*
 * The descriptors after the configuration's own, levels 2 and 3. *at is the
 * byte a failure names. Kept from Windows 7 (record 0024, section 3.4): the
 * walk ends at a bLength of 0; the endpoint count of the last interface is
 * never held to its bNumEndpoints; an interface association's bLength must
 * be 8 at level 2 too.
 *
 * IRQL: <= DISPATCH_LEVEL, the descriptor resident; no lock held or needed.
 */
static RU_U32 ruValidateWalk(RU_U8 *cfg, RU_U16 level, RU_VSTATE *s,
                             RU_U8 *numberSeen, RU_U8 **at)
{
    RU_U8 *end = cfg + ruTotal(cfg);
    RU_U8 *p = cfg + RU_CONFIGURATION_BYTES;
    int first = 1;
    RU_U32 interfaces = 0;
    RU_U8 len;
    RU_U8 number;
    RU_U8 alternate;

    while (p < end) {
        *at = p;
        if ((RU_UPTR)(end - p) < 2) {
            return RU_USBD_BAD_DESCRIPTOR;
        }
        len = p[0];
        if ((RU_UPTR)len > (RU_UPTR)(end - p)) {
            return RU_USBD_BAD_DESCRIPTOR_BLEN;
        }
        if (p[1] == RU_TYPE_INTERFACE) {
            if (len < RU_INTERFACE_BYTES ||
                (len != RU_INTERFACE_BYTES && level >= 3)) {
                return RU_USBD_BAD_DESCRIPTOR_BLEN;
            }
            number = p[RU_IF_NUMBER];
            alternate = p[RU_IF_ALTERNATE];
            if (first) {
                if (alternate != 0) {
                    *at = p + RU_IF_ALTERNATE;
                    return RU_USBD_BAD_INTERFACE_DESCRIPTOR;
                }
                interfaces++;
                s->Number = number;
                s->Alternate = 0;
                s->AlternateSeen[0] = 1;
                first = 0;
                s->EndpointsWanted = p[RU_IF_ENDPOINTS];
                s->EndpointsSeen = 0;
                numberSeen[number] = 1;
            } else {
                if (number == s->Number) {
                    /* Another setting of the interface now. */
                    if (s->AlternateSeen[alternate] == 1 ||
                        (s->Alternate >= alternate && level >= 3)) {
                        *at = p + RU_IF_ALTERNATE;
                        return RU_USBD_BAD_INTERFACE_DESCRIPTOR;
                    }
                } else {
                    /* A number seen before, or, at level 3, one lower than
                     * the interface now. */
                    if (numberSeen[number] == 1 ||
                        (s->Number > number && level >= 3)) {
                        *at = p + RU_IF_NUMBER;
                        return RU_USBD_BAD_INTERFACE_DESCRIPTOR;
                    }
                    if (alternate != 0) {
                        *at = p + RU_IF_ALTERNATE;
                        return RU_USBD_BAD_INTERFACE_DESCRIPTOR;
                    }
                    interfaces++;
                    numberSeen[number] = 1;
                    s->Number = number;
                    ruZero(s->AlternateSeen, sizeof(s->AlternateSeen));
                }
                /* The setting before this one, held to its bNumEndpoints. */
                if (s->EndpointsSeen != s->EndpointsWanted && level >= 3) {
                    return RU_USBD_BAD_NUMBER_OF_ENDPOINTS;
                }
                ruZero(s->EndpointSeen, sizeof(s->EndpointSeen));
                s->EndpointsSeen = 0;
                s->EndpointsWanted = p[RU_IF_ENDPOINTS];
                s->AlternateSeen[alternate] = 1;
                s->Alternate = alternate;
            }
        } else if (p[1] == RU_TYPE_ENDPOINT) {
            if (len < 7 || (len != 7 && level >= 3)) {
                return RU_USBD_BAD_DESCRIPTOR_BLEN;
            }
            if (first) {
                return RU_USBD_BAD_ENDPOINT_DESCRIPTOR;
            }
            if (s->EndpointSeen[p[2]] != 0) {
                *at = p + 2;
                return RU_USBD_BAD_ENDPOINT_ADDRESS;
            }
            s->EndpointSeen[p[2]] = 1;
            s->EndpointsSeen++;
        } else if (p[1] == RU_TYPE_IAD) {
            /* bFirstInterface (2) and bInterfaceCount (3). */
            if (len != 8 || (RU_U32)p[2] + (RU_U32)p[3] > 0x100 ||
                p[3] > cfg[4] || p[3] == 0) {
                return RU_USBD_BAD_IAD;
            }
        }
        if (len == 0) {
            break;
        }
        p += len;
    }
    if ((RU_U16)interfaces != (RU_U16)cfg[4]) {
        *at = cfg;
        return RU_USBD_BAD_NUMBER_OF_INTERFACES;
    }
    return RU_STATUS_SUCCESS;
}

/*
 * A configuration descriptor checked at Level (WDK 7.1's usbdlib.h: 1 the
 * header, 2 the walk, 3 the walk with the lengths, endpoint counts and order
 * of the USB specification). On a failure *Offset is the byte that failed,
 * on success NULL. Kept from Windows 7 (record 0024, section 3.4): a NULL
 * ConfigDesc or Offset answers STATUS_INVALID_PARAMETER, and a BufferLength
 * under 9 USBD_STATUS_BUFFER_TOO_SMALL, both with *Offset not written; level
 * 0 is level 1; a configuration with no interface is not walked; Tag is
 * Windows 7's pool tag, and the pool here takes none (NT 3.1 has no tagged
 * allocation).
 *
 * IRQL: <= DISPATCH_LEVEL, the descriptor resident; no lock held or needed.
 */
RU_U32 RU_API USBD_ValidateConfigurationDescriptor(void *ConfigDesc,
                                                   RU_U32 BufferLength,
                                                   RU_U16 Level,
                                                   RU_U8 **Offset, RU_U32 Tag)
{
    RU_U8 *cfg = (RU_U8 *)ConfigDesc;
    RU_U8 *at = cfg;
    RU_U8 *numberSeen;
    RU_VSTATE *s;
    RU_U32 total;
    RU_U32 status;

    (void)Tag;
    if (cfg == NULL || Offset == NULL) {
        return RU_STATUS_INVALID_PARAMETER;
    }
    if (BufferLength < RU_CONFIGURATION_BYTES) {
        return RU_USBD_BUFFER_TOO_SMALL;
    }
    if (cfg[0] < RU_CONFIGURATION_BYTES) {
        *Offset = cfg;
        return RU_USBD_BAD_DESCRIPTOR_BLEN;
    }
    if (cfg[1] != RU_TYPE_CONFIGURATION) {
        *Offset = cfg + 1;
        return RU_USBD_BAD_DESCRIPTOR_TYPE;
    }
    total = ruTotal(cfg);
    if (total > BufferLength ||
        total < ((RU_U32)cfg[4] + 1) * RU_CONFIGURATION_BYTES) {
        *Offset = cfg + RU_CFG_TOTAL_LENGTH;
        return RU_USBD_BAD_CONFIG_DESC_LENGTH;
    }
    if (Level <= 1 || cfg[4] == 0) {
        *Offset = NULL;
        return RU_STATUS_SUCCESS;
    }
    s = (RU_VSTATE *)RdcuUsbdAlloc((RU_U32)sizeof(RU_VSTATE));
    if (s == NULL) {
        *Offset = cfg;
        return RU_USBD_INSUFFICIENT_RESOURCES;
    }
    numberSeen = (RU_U8 *)RdcuUsbdAlloc(256);
    if (numberSeen == NULL) {
        RdcuUsbdFree(s);
        *Offset = cfg;
        return RU_USBD_INSUFFICIENT_RESOURCES;
    }
    ruZero((RU_U8 *)s, (RU_U32)sizeof(RU_VSTATE));
    ruZero(numberSeen, 256);
    status = ruValidateWalk(cfg, Level, s, numberSeen, &at);
    RdcuUsbdFree(s);
    RdcuUsbdFree(numberSeen);
    *Offset = (RU_S32)status < 0 ? at : NULL;
    return status;
}
