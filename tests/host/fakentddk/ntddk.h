/* Minimal kernel declarations for the network interface host tests.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_TEST_NTDDK_H
#define RDCU_TEST_NTDDK_H

#include <stddef.h>
#include "rdcutypes.h"

#define NTAPI __stdcall
#define NTKERNELAPI
#define DECLSPEC_IMPORT

#define FALSE 0
#define TRUE 1
#define PASSIVE_LEVEL 0
#define DISPATCH_LEVEL 2

typedef size_t SIZE_T;
typedef unsigned short WCHAR;
typedef LONG NTSTATUS;
typedef UCHAR KIRQL, *PKIRQL;
typedef int KSPIN_LOCK, *PKSPIN_LOCK;

/* Only the divide result reads LowPart. No binary kernel ABI is needed. */
typedef struct {
#ifdef _MSC_VER
    __int64 QuadPart;
#else
    long long QuadPart;
#endif
    ULONG LowPart;
    LONG HighPart;
} LARGE_INTEGER, *PLARGE_INTEGER;

typedef struct {
    USHORT Length;
    USHORT MaximumLength;
    WCHAR *Buffer;
} UNICODE_STRING;

typedef struct {
    int StackSize;
    struct _DRIVER_OBJECT *DriverObject;
} DEVICE_OBJECT, *PDEVICE_OBJECT;

typedef struct {
    int Opens;
    int Dereferences;
    int TableReferences;
    int TableDereferences;
    BOOLEAN ServiceOpen;
} FILE_OBJECT, *PFILE_OBJECT;

typedef VOID (NTAPI *PINTERFACE_REFERENCE)(PVOID);
typedef VOID (NTAPI *PINTERFACE_DEREFERENCE)(PVOID);

typedef struct {
    USHORT Size;
    USHORT Version;
    PVOID Context;
    PINTERFACE_REFERENCE InterfaceReference;
    PINTERFACE_DEREFERENCE InterfaceDereference;
} INTERFACE, *PINTERFACE;

typedef struct {
    ULONG Data1;
    USHORT Data2;
    USHORT Data3;
    UCHAR Data4[8];
} GUID;

typedef struct _IRP IRP, *PIRP;
typedef struct {
    UCHAR MajorFunction;
    UCHAR MinorFunction;
    PFILE_OBJECT FileObject;
    struct {
        struct { ULONG IoControlCode; } DeviceIoControl;
        struct { PVOID Argument1; } Others;
        struct {
            const GUID *InterfaceType;
            USHORT Size;
            USHORT Version;
            PINTERFACE Interface;
            PVOID InterfaceSpecificData;
        } QueryInterface;
    } Parameters;
    NTSTATUS (NTAPI *CompletionRoutine)(PDEVICE_OBJECT, PIRP, PVOID);
    PVOID Context;
    UCHAR Control;
} IO_STACK_LOCATION, *PIO_STACK_LOCATION;

typedef NTSTATUS (NTAPI *PDRIVER_DISPATCH)(PDEVICE_OBJECT, PIRP);
#define IRP_MJ_MAXIMUM_FUNCTION 0x1b
#define IRP_MJ_CREATE_NAMED_PIPE 0x01
#ifndef RDCU_FAKE_DRIVER_OBJECT
#define RDCU_FAKE_DRIVER_OBJECT
typedef struct _DRIVER_OBJECT {
    PDRIVER_DISPATCH MajorFunction[IRP_MJ_MAXIMUM_FUNCTION + 1];
} DRIVER_OBJECT, *PDRIVER_OBJECT;
#endif

struct _IRP {
    struct { NTSTATUS Status; ULONG Information; } IoStatus;
    int RequestorMode;
    IO_STACK_LOCATION Stack;
};

typedef struct _KDPC {
    VOID (*Routine)(struct _KDPC *, PVOID, PVOID, PVOID);
    PVOID Context;
} KDPC, *PKDPC;

typedef struct {
    ULONG DueMs;
    PKDPC Dpc;
} KTIMER;

typedef struct {
    VOID (*Routine)(PVOID);
    PVOID Context;
} WORK_QUEUE_ITEM;

typedef struct { BOOLEAN Signaled; } KEVENT, *PKEVENT;

#define STATUS_SUCCESS ((NTSTATUS)0)
#define STATUS_TIMEOUT ((NTSTATUS)0x102L)
#define STATUS_PENDING ((NTSTATUS)0x103L)
#define STATUS_MORE_PROCESSING_REQUIRED ((NTSTATUS)0xc0000016L)
#define STATUS_NO_SUCH_DEVICE ((NTSTATUS)0xc000000eL)
#define STATUS_NOT_SUPPORTED ((NTSTATUS)0xc00000bbL)
#define STATUS_INSUFFICIENT_RESOURCES ((NTSTATUS)0xc000009aL)
#define NT_SUCCESS(status) ((status) >= 0)

#define IRP_MJ_PNP 0x1b
#define IRP_MN_QUERY_INTERFACE 0x08
#define IRP_MN_QUERY_CAPABILITIES 0x09
#define IRP_MN_QUERY_ID 0x13
#define UNREFERENCED_PARAMETER(p) (void)(p)
#define IRP_MJ_INTERNAL_DEVICE_CONTROL 0x0f
#define SL_INVOKE_ON_SUCCESS 0x40
#define SL_INVOKE_ON_ERROR 0x80
#define SL_INVOKE_ON_CANCEL 0x20
#define FILE_READ_DATA 1
#define IO_NO_INCREMENT 0

enum { Executive, KernelMode, NotificationEvent, DelayedWorkQueue, NonPagedPool,
       CriticalWorkQueue };

/* The miniport's lookup thread (NT 3.50 and later). */
typedef PVOID HANDLE;
typedef ULONG KAFFINITY;
enum { SynchronizationEvent = 100, ThreadAffinityMask };
#define SYNCHRONIZE 0x00100000L
#define NtCurrentThread() ((HANDLE)-2)
extern signed char *KeNumberProcessors;    /* the import: a pointer */
NTSTATUS PsCreateSystemThread(HANDLE *thread, ULONG access, PVOID attributes,
                              HANDLE process, PVOID client, VOID (*start)(PVOID),
                              PVOID context);
NTSTATUS PsTerminateSystemThread(NTSTATUS status);
NTSTATUS ObReferenceObjectByHandle(HANDLE handle, ULONG access, PVOID type,
                                   int mode, PVOID *object, PVOID information);
NTSTATUS ZwClose(HANDLE handle);
NTSTATUS KeDelayExecutionThread(int mode, BOOLEAN alertable, PLARGE_INTEGER due);
NTSTATUS ZwSetInformationThread(HANDLE thread, int kind, PVOID data, ULONG size);

VOID KeInitializeSpinLock(PKSPIN_LOCK lock);
VOID NTAPI KeAcquireSpinLock(PKSPIN_LOCK lock, PKIRQL oldIrql);
VOID NTAPI KeReleaseSpinLock(PKSPIN_LOCK lock, KIRQL oldIrql);
VOID KeInitializeTimer(KTIMER *timer);
BOOLEAN KeSetTimer(KTIMER *timer, LARGE_INTEGER due, PKDPC dpc);
VOID KeInitializeDpc(PKDPC dpc, VOID (*routine)(PKDPC, PVOID, PVOID, PVOID),
                     PVOID context);
VOID ExInitializeWorkItem(WORK_QUEUE_ITEM *item, VOID (*routine)(PVOID), PVOID context);
VOID ExQueueWorkItem(WORK_QUEUE_ITEM *item, int queue);
VOID KeInitializeEvent(PKEVENT event, int type, BOOLEAN initial);
LONG KeSetEvent(PKEVENT event, int increment, BOOLEAN wait);
NTSTATUS KeWaitForSingleObject(PVOID object, int reason, int mode,
                               BOOLEAN alertable, PLARGE_INTEGER timeout);
NTSTATUS KeDelayExecutionThread(int mode, BOOLEAN alertable, PLARGE_INTEGER delay);
VOID NTAPI KeQueryTickCount(PLARGE_INTEGER ticks);
ULONG KeQueryTimeIncrement(void);
LARGE_INTEGER RtlExtendedIntegerMultiply(LARGE_INTEGER value, LONG multiplier);
LARGE_INTEGER RtlExtendedLargeIntegerDivide(LARGE_INTEGER value, ULONG divisor,
                                           ULONG *remainder);
VOID NTAPI RtlZeroMemory(PVOID memory, SIZE_T bytes);

NTSTATUS IoGetDeviceObjectPointer(UNICODE_STRING *name, ULONG access,
                                  PFILE_OBJECT *file, PDEVICE_OBJECT *device);
PIRP IoAllocateIrp(int stackSize, BOOLEAN chargeQuota);
PIO_STACK_LOCATION IoGetNextIrpStackLocation(PIRP irp);
NTSTATUS NTAPI IoCallDriver(PDEVICE_OBJECT device, PIRP irp);
VOID IoFreeIrp(PIRP irp);
VOID NTAPI ObDereferenceObject(PVOID object);
PVOID ExAllocatePool(int pool, SIZE_T bytes);
VOID ExFreePool(PVOID memory);
ULONG DbgPrint(const char *format, ...);

#endif
