/*
 * rdcu_usbd_kit.c - no part of the image: compiled by scripts\build-usbd.ps1
 * against the USB headers of each kit that has them (the Windows 98 SE DDK,
 * the Windows 2000 DDK, WDK 7.1; design record 0024, section 10), so that a
 * layout or constant of rdcu_usbd.h that is not the kit's stops the build.
 */

#include <windows.h>
#include <stddef.h>
typedef LONG NTSTATUS;
typedef PVOID PDEVICE_OBJECT;
#define PAGE_SIZE 0x1000
#ifndef DEFINE_GUID
#define DEFINE_GUID(n, a, b, c, d, e, f, g, h, i, j, k) typedef int ru_guid_##n
#endif
#define _USBD_
#include <usbdi.h>
#include <usbdlib.h>
#include "rdcu_usbd.h"

#define SAME(name, cond) typedef char ru_assert_##name[(cond) ? 1 : -1]
#define OFF(name, a, af, b, bf) \
    SAME(name, offsetof(a, af) == offsetof(b, bf) && \
         sizeof(((a *)0)->af) == sizeof(((b *)0)->bf))

SAME(pipe, sizeof(RU_PIPE) == sizeof(USBD_PIPE_INFORMATION));
OFF(p1, RU_PIPE, MaximumPacketSize, USBD_PIPE_INFORMATION, MaximumPacketSize);
OFF(p2, RU_PIPE, EndpointAddress, USBD_PIPE_INFORMATION, EndpointAddress);
OFF(p3, RU_PIPE, Interval, USBD_PIPE_INFORMATION, Interval);
OFF(p4, RU_PIPE, PipeType, USBD_PIPE_INFORMATION, PipeType);
OFF(p5, RU_PIPE, PipeHandle, USBD_PIPE_INFORMATION, PipeHandle);
OFF(p6, RU_PIPE, MaximumTransferSize, USBD_PIPE_INFORMATION, MaximumTransferSize);
OFF(p7, RU_PIPE, PipeFlags, USBD_PIPE_INFORMATION, PipeFlags);

OFF(i1, RU_IFACE, Length, USBD_INTERFACE_INFORMATION, Length);
OFF(i2, RU_IFACE, InterfaceNumber, USBD_INTERFACE_INFORMATION, InterfaceNumber);
OFF(i3, RU_IFACE, AlternateSetting, USBD_INTERFACE_INFORMATION, AlternateSetting);
OFF(i4, RU_IFACE, Class, USBD_INTERFACE_INFORMATION, Class);
OFF(i5, RU_IFACE, SubClass, USBD_INTERFACE_INFORMATION, SubClass);
OFF(i6, RU_IFACE, Protocol, USBD_INTERFACE_INFORMATION, Protocol);
OFF(i7, RU_IFACE, Reserved, USBD_INTERFACE_INFORMATION, Reserved);
OFF(i8, RU_IFACE, InterfaceHandle, USBD_INTERFACE_INFORMATION, InterfaceHandle);
OFF(i9, RU_IFACE, NumberOfPipes, USBD_INTERFACE_INFORMATION, NumberOfPipes);
SAME(i10, offsetof(RU_IFACE, Pipes) == offsetof(USBD_INTERFACE_INFORMATION, Pipes));
SAME(i11, RU_IFACE_BYTES(0) + 3 * sizeof(RU_PIPE) == RU_IFACE_BYTES(3));
#ifndef OSR21_COMPAT
SAME(i12, RU_IFACE_BYTES(3) == GET_USBD_INTERFACE_SIZE(3));
SAME(i13, sizeof(RU_IFACE) == sizeof(USBD_INTERFACE_INFORMATION));
SAME(s0, sizeof(RU_SELECT) == sizeof(struct _URB_SELECT_CONFIGURATION));
#endif

OFF(s1, RU_SELECT, Length, struct _URB_HEADER, Length);
OFF(s2, RU_SELECT, Function, struct _URB_HEADER, Function);
OFF(s3, RU_SELECT, Status, struct _URB_HEADER, Status);
OFF(s4, RU_SELECT, UsbdDeviceHandle, struct _URB_HEADER, UsbdDeviceHandle);
OFF(s5, RU_SELECT, UsbdFlags, struct _URB_HEADER, UsbdFlags);
OFF(s6, RU_SELECT, ConfigurationDescriptor, struct _URB_SELECT_CONFIGURATION, ConfigurationDescriptor);
OFF(s7, RU_SELECT, ConfigurationHandle, struct _URB_SELECT_CONFIGURATION, ConfigurationHandle);
SAME(s8, offsetof(RU_SELECT, Interface) == offsetof(struct _URB_SELECT_CONFIGURATION, Interface));

SAME(l0, sizeof(RU_LIST) == sizeof(USBD_INTERFACE_LIST_ENTRY));
OFF(l1, RU_LIST, InterfaceDescriptor, USBD_INTERFACE_LIST_ENTRY, InterfaceDescriptor);
OFF(l2, RU_LIST, Interface, USBD_INTERFACE_LIST_ENTRY, Interface);
SAME(v0, sizeof(RU_VERSION) == sizeof(USBD_VERSION_INFORMATION));
OFF(v1, RU_VERSION, USBDI_Version, USBD_VERSION_INFORMATION, USBDI_Version);
OFF(v2, RU_VERSION, Supported_USB_Version, USBD_VERSION_INFORMATION, Supported_USB_Version);

SAME(c0, RU_CONFIGURATION_BYTES == sizeof(USB_CONFIGURATION_DESCRIPTOR));
SAME(c1, RU_CFG_TOTAL_LENGTH == offsetof(USB_CONFIGURATION_DESCRIPTOR, wTotalLength));
SAME(d0, RU_INTERFACE_BYTES == sizeof(USB_INTERFACE_DESCRIPTOR));
SAME(d1, RU_IF_NUMBER == offsetof(USB_INTERFACE_DESCRIPTOR, bInterfaceNumber));
SAME(d2, RU_IF_ALTERNATE == offsetof(USB_INTERFACE_DESCRIPTOR, bAlternateSetting));
SAME(d3, RU_IF_ENDPOINTS == offsetof(USB_INTERFACE_DESCRIPTOR, bNumEndpoints));
SAME(d4, RU_IF_CLASS == offsetof(USB_INTERFACE_DESCRIPTOR, bInterfaceClass));
SAME(d5, RU_IF_SUBCLASS == offsetof(USB_INTERFACE_DESCRIPTOR, bInterfaceSubClass));
SAME(d6, RU_IF_PROTOCOL == offsetof(USB_INTERFACE_DESCRIPTOR, bInterfaceProtocol));
SAME(k0, RU_TYPE_CONFIGURATION == USB_CONFIGURATION_DESCRIPTOR_TYPE);
SAME(k1, RU_TYPE_INTERFACE == USB_INTERFACE_DESCRIPTOR_TYPE);
SAME(k2, RU_URB_SELECT_CONFIGURATION == URB_FUNCTION_SELECT_CONFIGURATION);
SAME(k3, RU_PIPE_CONTROL == UsbdPipeTypeControl);
SAME(k4, RU_PIPE_ISOCHRONOUS == UsbdPipeTypeIsochronous);
SAME(k5, RU_PIPE_BULK == UsbdPipeTypeBulk);
SAME(k6, RU_PIPE_INTERRUPT == UsbdPipeTypeInterrupt);
#ifdef RU_KIT_HAS_MAX_TRANSFER
SAME(k7, RU_DEFAULT_MAXIMUM_TRANSFER_SIZE == USBD_DEFAULT_MAXIMUM_TRANSFER_SIZE);
#endif

/* Windows 7's four (design record 0024, section 3.4): the USBD_STATUS values,
 * which only WDK 7.1's usb.h of the kits has. */
#ifdef USBD_STATUS_BAD_DESCRIPTOR
SAME(u0, RU_USBD_INSUFFICIENT_RESOURCES == (RU_U32)USBD_STATUS_INSUFFICIENT_RESOURCES);
SAME(u1, RU_USBD_BUFFER_TOO_SMALL == (RU_U32)USBD_STATUS_BUFFER_TOO_SMALL);
SAME(u2, RU_USBD_BAD_DESCRIPTOR == (RU_U32)USBD_STATUS_BAD_DESCRIPTOR);
SAME(u3, RU_USBD_BAD_DESCRIPTOR_BLEN == (RU_U32)USBD_STATUS_BAD_DESCRIPTOR_BLEN);
SAME(u4, RU_USBD_BAD_DESCRIPTOR_TYPE == (RU_U32)USBD_STATUS_BAD_DESCRIPTOR_TYPE);
SAME(u5, RU_USBD_BAD_INTERFACE_DESCRIPTOR == (RU_U32)USBD_STATUS_BAD_INTERFACE_DESCRIPTOR);
SAME(u6, RU_USBD_BAD_ENDPOINT_DESCRIPTOR == (RU_U32)USBD_STATUS_BAD_ENDPOINT_DESCRIPTOR);
SAME(u7, RU_USBD_BAD_IAD == (RU_U32)USBD_STATUS_BAD_INTERFACE_ASSOC_DESCRIPTOR);
SAME(u8, RU_USBD_BAD_CONFIG_DESC_LENGTH == (RU_U32)USBD_STATUS_BAD_CONFIG_DESC_LENGTH);
SAME(u9, RU_USBD_BAD_NUMBER_OF_INTERFACES == (RU_U32)USBD_STATUS_BAD_NUMBER_OF_INTERFACES);
SAME(u10, RU_USBD_BAD_NUMBER_OF_ENDPOINTS == (RU_U32)USBD_STATUS_BAD_NUMBER_OF_ENDPOINTS);
SAME(u11, RU_USBD_BAD_ENDPOINT_ADDRESS == (RU_U32)USBD_STATUS_BAD_ENDPOINT_ADDRESS);
SAME(u12, RU_TYPE_ENDPOINT == USB_ENDPOINT_DESCRIPTOR_TYPE);
SAME(u13, RU_TYPE_IAD == USB_INTERFACE_ASSOCIATION_DESCRIPTOR_TYPE);
#endif
