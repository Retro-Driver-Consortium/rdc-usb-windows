/*
 * fakewin/setupapi.h - the SetupAPI structures and flags the system disk's
 * path is read through (src/installer/rdcu_inst_bootp.c), for its host suite
 * (tests/host/test_bootp.c). The suite supplies the routines; the shapes are
 * the platform's on x86. C89.
 */

#ifndef RDCU_FAKEWIN_SETUPAPI_H
#define RDCU_FAKEWIN_SETUPAPI_H

#include "windows.h"

typedef void *HDEVINFO;

typedef struct _SP_DEVINFO_DATA {
    DWORD cbSize;
    GUID ClassGuid;
    DWORD DevInst;
    ULONG_PTR Reserved;
} SP_DEVINFO_DATA, *PSP_DEVINFO_DATA;

typedef struct _SP_DEVICE_INTERFACE_DATA {
    DWORD cbSize;
    GUID InterfaceClassGuid;
    DWORD Flags;
    ULONG_PTR Reserved;
} SP_DEVICE_INTERFACE_DATA, *PSP_DEVICE_INTERFACE_DATA;

typedef struct _SP_DEVICE_INTERFACE_DETAIL_DATA_A {
    DWORD cbSize;
    char DevicePath[1];
} SP_DEVICE_INTERFACE_DETAIL_DATA_A, *PSP_DEVICE_INTERFACE_DETAIL_DATA_A;

#define DIGCF_PRESENT           0x00000002UL
#define DIGCF_DEVICEINTERFACE   0x00000010UL

#endif /* RDCU_FAKEWIN_SETUPAPI_H */
