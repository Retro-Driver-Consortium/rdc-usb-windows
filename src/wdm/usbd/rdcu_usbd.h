/*
 * rdcu_usbd.h - what this project's usbd.sys is made of (design record 0024):
 * the structures its routines read and build, and the routines.
 *
 * The layouts, names and constants are facts of the kits' usbdi.h, usbdlib.h
 * and usb100.h (the Windows 98 SE DDK, the Windows 2000 DDK and WDK 7.1; the
 * record's header has their SHA-256), written here under names of this
 * project, because the NT 4.0 DDK the image is built with has no USB header.
 * rdcu_usbd_kit.c holds each against those kits' headers in the build.
 *
 * Nothing here needs a kernel header: the host suite includes it as it is.
 */

#ifndef RDCU_USBD_H
#define RDCU_USBD_H

#include <stddef.h>

typedef unsigned char  RU_U8;
typedef unsigned short RU_U16;
typedef unsigned int   RU_U32;
typedef int            RU_S32;

#if defined(_MSC_VER) || defined(__WATCOMC__)
#define RU_API __stdcall
#else
#define RU_API
#endif

/* An address as a number. */
#if defined(_WIN64)
typedef unsigned __int64 RU_UPTR;
#else
typedef unsigned long RU_UPTR;
#endif

/* USB 2.0, table 9-5: descriptor types; tables 9-10 and 9-12: the sizes. */
#define RU_TYPE_CONFIGURATION     0x02
#define RU_TYPE_INTERFACE         0x04
#define RU_CONFIGURATION_BYTES    9
#define RU_INTERFACE_BYTES        9

/* Offsets in a configuration descriptor and an interface descriptor. */
#define RU_CFG_TOTAL_LENGTH       2
#define RU_IF_NUMBER              2
#define RU_IF_ALTERNATE           3
#define RU_IF_ENDPOINTS           4
#define RU_IF_CLASS               5
#define RU_IF_SUBCLASS            6
#define RU_IF_PROTOCOL            7

#define RU_URB_SELECT_CONFIGURATION       0x0000
#define RU_DEFAULT_MAXIMUM_TRANSFER_SIZE  4096      /* PAGE_SIZE on x86 */
#define RU_URB_LENGTH_MAX                 0xFFFF    /* UrbHeader.Length is a USHORT */

/* USBD_PIPE_TYPE */
#define RU_PIPE_CONTROL           0
#define RU_PIPE_ISOCHRONOUS       1
#define RU_PIPE_BULK              2
#define RU_PIPE_INTERRUPT         3

/* What USBD_GetUSBDIVersion answers: Windows 98 SE's (question 682). */
#define RU_USBDI_VERSION          0x00000200
#define RU_USB_VERSION            0x00000100

/* USBD_PIPE_INFORMATION */
typedef struct RU_PIPE {
    RU_U16 MaximumPacketSize;
    RU_U8  EndpointAddress;
    RU_U8  Interval;
    RU_U32 PipeType;
    void  *PipeHandle;
    RU_U32 MaximumTransferSize;
    RU_U32 PipeFlags;
} RU_PIPE;

/* USBD_INTERFACE_INFORMATION */
typedef struct RU_IFACE {
    RU_U16 Length;
    RU_U8  InterfaceNumber;
    RU_U8  AlternateSetting;
    RU_U8  Class;
    RU_U8  SubClass;
    RU_U8  Protocol;
    RU_U8  Reserved;
    void  *InterfaceHandle;
    RU_U32 NumberOfPipes;
    RU_PIPE Pipes[1];
} RU_IFACE;

/* struct _URB_SELECT_CONFIGURATION, its header spelled out */
typedef struct RU_SELECT {
    RU_U16 Length;
    RU_U16 Function;
    RU_U32 Status;
    void  *UsbdDeviceHandle;
    RU_U32 UsbdFlags;
    void  *ConfigurationDescriptor;
    void  *ConfigurationHandle;
    RU_IFACE Interface;
} RU_SELECT;

/* USBD_INTERFACE_LIST_ENTRY */
typedef struct RU_LIST {
    void     *InterfaceDescriptor;
    RU_IFACE *Interface;
} RU_LIST;

/* USBD_VERSION_INFORMATION */
typedef struct RU_VERSION {
    RU_U32 USBDI_Version;
    RU_U32 Supported_USB_Version;
} RU_VERSION;

#define RU_SELECT_BYTES       ((RU_U32)offsetof(RU_SELECT, Interface))
#define RU_IFACE_BYTES(pipes) ((RU_U32)offsetof(RU_IFACE, Pipes) + \
                               (RU_U32)(pipes) * (RU_U32)sizeof(RU_PIPE))
/* Zero bytes after the URB, outside its Length (record 0024, section 4,
 * item 5): the declared Pipes[0] of a last interface with no endpoint. */
#define RU_RESERVE_BYTES      ((RU_U32)sizeof(RU_PIPE))

/* The answers of the four routines Windows 7's usbd.sys added to the client
 * set (design record 0024, section 3.4): NTSTATUS values of ntstatus.h and
 * USBD_STATUS values of WDK 7.1's usb.h (rdcu_usbd_kit.c holds the latter). */
#define RU_STATUS_SUCCESS                 0x00000000UL
#define RU_STATUS_INVALID_PARAMETER       0xC000000DUL
#define RU_STATUS_INTEGER_OVERFLOW        0xC0000095UL
#define RU_STATUS_NOT_SUPPORTED           0xC00000BBUL
#define RU_USBD_INSUFFICIENT_RESOURCES    0xC0001000UL
#define RU_USBD_BUFFER_TOO_SMALL          0xC0003000UL
#define RU_USBD_BAD_DESCRIPTOR            0xC0100000UL
#define RU_USBD_BAD_DESCRIPTOR_BLEN       0xC0100001UL
#define RU_USBD_BAD_DESCRIPTOR_TYPE       0xC0100002UL
#define RU_USBD_BAD_INTERFACE_DESCRIPTOR  0xC0100003UL
#define RU_USBD_BAD_ENDPOINT_DESCRIPTOR   0xC0100004UL
#define RU_USBD_BAD_IAD                   0xC0100005UL
#define RU_USBD_BAD_CONFIG_DESC_LENGTH    0xC0100006UL
#define RU_USBD_BAD_NUMBER_OF_INTERFACES  0xC0100007UL
#define RU_USBD_BAD_NUMBER_OF_ENDPOINTS   0xC0100008UL
#define RU_USBD_BAD_ENDPOINT_ADDRESS      0xC0100009UL

/* USB 2.0 ECN, Interface Association Descriptor: its type. */
#define RU_TYPE_ENDPOINT          0x05
#define RU_TYPE_IAD               0x0B

/* wdm.h: PLUGPLAY_REGKEY_DRIVER, STANDARD_RIGHTS_ALL; KeyValueFullInformation
 * and the offset of DataOffset in KEY_VALUE_FULL_INFORMATION (TitleIndex,
 * Type, DataOffset, DataLength, NameLength, Name). */
#define RU_REGKEY_DRIVER          2
#define RU_STANDARD_RIGHTS_ALL    0x001F0000UL
#define RU_FULL_INFO_DATA_OFFSET  8
#define RU_FULL_INFO_BYTES        0x18

/* Nonpaged memory, from the system or from the host test.
 * IRQL: <= DISPATCH_LEVEL; no lock needed, the caller may hold one. */
void *RdcuUsbdAlloc(RU_U32 bytes);
void RdcuUsbdFree(void *p);

/* The kernel calls the registry routines make (rdcu_usbd_drv.c in the image,
 * the host suite's own in the suite). IRQL: PASSIVE_LEVEL; no lock held.
 *   RdcuUsbdAllocPaged: paged memory, freed with RdcuUsbdFree.
 *   RdcuUsbdQueryFull: RtlInitUnicodeString of Name, then ZwQueryValueKey
 *     of KeyValueFullInformation into Buffer; its NTSTATUS.
 *   RdcuUsbdOpenDriverKey: IoOpenDeviceRegistryKey(Pdo,
 *     PLUGPLAY_REGKEY_DRIVER, STANDARD_RIGHTS_ALL); its NTSTATUS.
 *   RdcuUsbdCloseKey: ZwClose. */
void *RdcuUsbdAllocPaged(RU_U32 bytes);
RU_U32 RdcuUsbdQueryFull(void *Handle, RU_U16 *Name, void *Buffer,
                         RU_U32 Length, RU_U32 *ResultLength);
RU_U32 RdcuUsbdOpenDriverKey(void *Pdo, void **Handle);
void RdcuUsbdCloseKey(void *Handle);

/* The exports. IRQL and locks: at each function in rdcu_usbd.c. */
void *RU_API USBD_ParseDescriptors(void *DescriptorBuffer, RU_U32 TotalLength,
                                   void *StartPosition, RU_S32 DescriptorType);
void *RU_API USBD_ParseConfigurationDescriptorEx(
    void *ConfigurationDescriptor, void *StartPosition, RU_S32 InterfaceNumber,
    RU_S32 AlternateSetting, RU_S32 InterfaceClass, RU_S32 InterfaceSubClass,
    RU_S32 InterfaceProtocol);
void *RU_API USBD_ParseConfigurationDescriptor(void *ConfigurationDescriptor,
                                               RU_U8 InterfaceNumber,
                                               RU_U8 AlternateSetting);
RU_U32 RU_API USBD_GetInterfaceLength(void *InterfaceDescriptor, void *BufferEnd);
RU_SELECT *RU_API USBD_CreateConfigurationRequestEx(void *ConfigurationDescriptor,
                                                    RU_LIST *InterfaceList);
RU_SELECT *RU_API USBD_CreateConfigurationRequest(void *ConfigurationDescriptor,
                                                  RU_U16 *Siz);
void RU_API USBD_GetUSBDIVersion(RU_VERSION *VersionInformation);
RU_U32 RU_API USBD_CalculateUsbBandwidth(RU_U32 MaxPacketSize, RU_U8 EndpointType,
                                         RU_U8 LowSpeed);
void RU_API USBD_Debug_LogEntry(char *Name, RU_U32 Info1, RU_U32 Info2,
                                RU_U32 Info3);

/* Windows 7's four (design record 0024, section 3.4); the prototypes of WDK
 * 7.1's usbdlib.h, and for USBD_GetRegistryKeyValue, which no kit header
 * declares, the five arguments Windows 7's usbd.sys takes. */
RU_U32 RU_API USBD_QueryBusTime(void *RootHubPdo, RU_U32 *CurrentFrame);
RU_U32 RU_API USBD_GetRegistryKeyValue(void *Handle, RU_U16 *KeyNameString,
                                       RU_U32 KeyNameStringLength, void *Data,
                                       RU_U32 DataLength);
RU_U32 RU_API USBD_GetPdoRegistryParameter(void *PhysicalDeviceObject,
                                           void *Parameter,
                                           RU_U32 ParameterLength,
                                           RU_U16 *KeyName,
                                           RU_U32 KeyNameLength);
RU_U32 RU_API USBD_ValidateConfigurationDescriptor(void *ConfigDesc,
                                                   RU_U32 BufferLength,
                                                   RU_U16 Level,
                                                   RU_U8 **Offset, RU_U32 Tag);

#endif /* RDCU_USBD_H */
