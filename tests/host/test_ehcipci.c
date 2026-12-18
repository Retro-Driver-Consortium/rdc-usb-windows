/*
 * EHCI PCI writes and register services against fake hardware.
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rdcuhost.h"
#include "../ehci/rdcu_ehci_pure.h"
#include "test_harness.h"

typedef RDCU_U32 ULONG;
typedef RDCU_I32 LONG, *PLONG;
typedef __int64 LONGLONG;
typedef union { LONGLONG QuadPart; } LARGE_INTEGER;
typedef unsigned char UCHAR, *PUCHAR;
typedef RDCU_U16 USHORT, *PUSHORT;
typedef ULONG *PULONG;
typedef int KIRQL;
typedef int BOOLEAN;
typedef RDCU_UPTR ULONG_PTR;
typedef RDCU_I32 NTSTATUS;
typedef void *PVOID;
typedef struct { int StackSize, Refs; } DEVICE_OBJECT, *PDEVICE_OBJECT;
typedef struct { int Signalled; } KEVENT, *PKEVENT;
typedef struct _IRP *PIRP;
#define NTAPI
#define FALSE 0
#define TRUE 1
#define NonPagedPool 0
#define RDCU_EHCI_TAG 1234
#define UsbMemCpy memcpy
#define LOG_ERR 0
#define LOG_INFO 2

static unsigned int PortRefusedLogs;

static void UsbLog(int level, const char *format, ...)
{
    if (strcmp(format, "resume: configuration header restore attempted (BAR at %02x %08x, command %04x)\n") == 0) {
        CHECK(level == LOG_INFO, "D0 reports its repair attempt");
        return;
    }
    if (strstr(format, "in no started controller's window") != NULL) {
        CHECK(level == LOG_ERR, "out-of-window port access is logged as an error");
        PortRefusedLogs++;
        return;
    }
    CHECK(level == LOG_INFO &&
          strcmp(format, "%02x:%02x.%u: PCI configuration write at offset %02xh failed (status %d, %u of %u bytes written)\n") == 0,
          "PCI write failures use the warning level and report the byte count");
}
#define PASSIVE_LEVEL 0
#define DISPATCH_LEVEL 2
#define STATUS_NOT_SUPPORTED ((NTSTATUS)0xC00000BBUL)
#define STATUS_MORE_PROCESSING_REQUIRED ((NTSTATUS)0xC0000016UL)
#define STATUS_SUCCESS 0
#define STATUS_TIMEOUT 0x102
#define STATUS_PENDING 0x103
#define NT_SUCCESS(s) ((s) >= 0)
#define NotificationEvent 0
#define Executive 0
#define KernelMode 0
#define IRP_MJ_PNP 0x1B
#define IRP_MN_WRITE_CONFIG 0x10
#define PCI_WHICHSPACE_CONFIG 0
#define SL_INVOKE_ON_SUCCESS 0x40
#define SL_INVOKE_ON_ERROR 0x80
#define SL_INVOKE_ON_CANCEL 0x20
#define PCIConfiguration 4

typedef struct {
    union {
        ULONG AsULONG;
        struct { unsigned DeviceNumber:5, FunctionNumber:3; } bits;
    } u;
} PCI_SLOT_NUMBER;

typedef struct {
    int MajorFunction, MinorFunction, Control;
    NTSTATUS (NTAPI *CompletionRoutine)(PDEVICE_OBJECT, PIRP, PVOID);
    PVOID Context;
    struct {
        struct { ULONG WhichSpace; PVOID Buffer; ULONG Offset, Length; } ReadWriteConfig;
    } Parameters;
} IO_STACK_LOCATION, *PIO_STACK_LOCATION;

struct _IRP {
    struct { NTSTATUS Status; ULONG_PTR Information; } IoStatus;
    IO_STACK_LOCATION Next;
};

typedef struct {
    ULONG HcType, WinKind, PciId, StartBar0, StartCmd, MmioRaw, MmioLen;
    BOOLEAN PciKnown, StartHeaderValid;
    LONG PciWriteActive;
    UCHAR PciBus, PciDev, PciFn;
    PDEVICE_OBJECT Self, Pdo;
    struct RdcuHost *Host;
} RDCU_EHCI_EXT, *PRDCU_EHCI_EXT;
struct RdcuHost {
    PRDCU_EHCI_EXT Fdo;
    ULONG Number, WindowLen;
    PVOID Window;
    UCHAR Bus, Dev, Fn;
};

static struct _IRP Request;
static PDEVICE_OBJECT PciPdo;
static int Vmm, Irql, NoMemory, Pending, Calls, Waits, Frees, HalCalls;
static int EarlyReturns, NeverComplete, Delays, Complete, PoolLive, ApplyWrite;
static ULONG Clock, DelayMs, WaitLeft;
static LONG RdcuEhciJobs;
static struct { void (*DriverUnload)(void); } Driver;
static void Unload(void) {}
#define RdcuEhciDriver (&Driver)
static UCHAR Command[2];
static ULONG Bar, PciIdentity = 0x86UL;
static int CompleteAfterRead, RepairBar;
static int ReadsUntilGone = -1;
static NTSTATUS PciStatus;
static ULONG_PTR PciCount;
static ULONG ExpectedOffset, ExpectedLength;
static unsigned char Payload[4] = { 0x25, 0x61, 0xC4, 0x99 };
static unsigned char Expected[4];

static int RdcuPlatIsVmm(void) { return Vmm; }
static int KeGetCurrentIrql(void) { return Irql; }
RDCU_U32 RdcuSvcClockMs(void) { return Clock; }
static LONG InterlockedExchange(volatile LONG *Value, LONG New)
{
    LONG old = *Value;
    *Value = New;
    return old;
}
static LONG InterlockedCompareExchange(LONG *Value, LONG New, LONG Compare)
{
    LONG old = *Value;
    if (old == Compare) {
        *Value = New;
    }
    return old;
}
static LONG InterlockedIncrement(volatile LONG *Value) { return ++*Value; }
static LONG InterlockedDecrement(volatile LONG *Value) { return --*Value; }
static void ObReferenceObject(PDEVICE_OBJECT Device) { Device->Refs++; }
static void ObDereferenceObject(PDEVICE_OBJECT Device) { Device->Refs--; }
static PVOID ExAllocatePoolWithTag(int Pool, size_t Size, ULONG Tag)
{
    PVOID block;

    CHECK(Pool == NonPagedPool && Tag == RDCU_EHCI_TAG, "completion context is nonpaged");
    block = NoMemory == 2 ? NULL : malloc(Size);
    if (block != NULL) {
        PoolLive++;
    }
    return block;
}
static void ExFreePool(PVOID Block)
{
    PoolLive--;
    free(Block);
}

static PIRP IoAllocateIrp(int StackSize, int ChargeQuota)
{
    CHECK_EQ(StackSize, PciPdo->StackSize, "allocate for the PDO's stack");
    CHECK_EQ(ChargeQuota, FALSE, "do not charge quota");
    memset(&Request, 0, sizeof(Request));
    Complete = 0;
    return NoMemory == 1 ? NULL : &Request;
}

static void IoFreeIrp(PIRP Irp)
{
    CHECK(Irp == &Request && Complete && PoolLive > 0 && RdcuEhciJobs > 0, "free after completion");
    Frees++;
}

#define IoGetNextIrpStackLocation(i) (&(i)->Next)
#define KeInitializeEvent(e, t, s) ((e)->Signalled = (s))
#define KeSetEvent(e, boost, wait) ((e)->Signalled = 1)

static void CompleteWrite(void)
{
    CHECK(!Complete && PoolLive == 1 && RdcuEhciJobs == 1, "request survives until completion");
    CHECK(memcmp(Request.Next.Parameters.ReadWriteConfig.Buffer, Expected, ExpectedLength) == 0,
          "PDO still has the original payload");
    if (ApplyWrite) {
        ULONG at = Request.Next.Parameters.ReadWriteConfig.Offset;
        ULONG count = Request.Next.Parameters.ReadWriteConfig.Length;
        const UCHAR *bytes = Request.Next.Parameters.ReadWriteConfig.Buffer;

        if (at >= 4 && at <= 5 && count <= 6 - at) {
            memcpy(Command + at - 4, bytes, count);
        } else if (at == 0x10 && count == 4) {
            Bar = (ULONG)bytes[0] | ((ULONG)bytes[1] << 8) |
                  ((ULONG)bytes[2] << 16) | ((ULONG)bytes[3] << 24);
            RepairBar = 0;
            ExpectedOffset = 4;
            ExpectedLength = 1;
            Expected[0] = 6;
            Expected[1] = 0;
        } else {
            CHECK(0, "apply a Command or BAR write");
        }
    }
    Complete = 1;
    Request.IoStatus.Status = PciStatus;
    if (PciCount != (ULONG_PTR)-1) {
        Request.IoStatus.Information = PciCount;
    }
    if (ApplyWrite && Request.Next.Parameters.ReadWriteConfig.Offset == 0x10) {
        PciCount = 1;
    }
    CHECK_EQ(Request.Next.CompletionRoutine(PciPdo, &Request, Request.Next.Context),
             STATUS_MORE_PROCESSING_REQUIRED, "stop I/O manager disposal");
}

static NTSTATUS IoCallDriver(PDEVICE_OBJECT Pdo, PIRP Irp)
{
    PIO_STACK_LOCATION next = IoGetNextIrpStackLocation(Irp);

    Calls++;
    CHECK(Pdo == PciPdo, "send to the underlying PCI PDO");
    CHECK_EQ(next->MajorFunction, IRP_MJ_PNP, "PnP major function");
    CHECK_EQ(next->MinorFunction, IRP_MN_WRITE_CONFIG, "write-config minor function");
    CHECK_EQ(next->Control, 0xE0, "completion called on success, error and cancel");
    CHECK_EQ(next->Parameters.ReadWriteConfig.WhichSpace, PCI_WHICHSPACE_CONFIG, "PCI configuration space");
    CHECK_EQ(next->Parameters.ReadWriteConfig.Offset, ExpectedOffset, "correct PCI offset");
    CHECK_EQ(next->Parameters.ReadWriteConfig.Length, ExpectedLength, "exact byte count");
    CHECK(next->Parameters.ReadWriteConfig.Buffer != Payload &&
          memcmp(next->Parameters.ReadWriteConfig.Buffer, Expected, ExpectedLength) == 0,
          "send a private copy of the write buffer");
    CHECK_EQ(Irp->IoStatus.Status, STATUS_NOT_SUPPORTED, "unhandled IRP starts failed");
    CHECK_EQ(Irp->IoStatus.Information, (ULONG_PTR)-1, "distinguish unreported counts");
    if (Pending) {
        return STATUS_PENDING;
    }
    CompleteWrite();
    return PciStatus;
}

static NTSTATUS KeWaitForSingleObject(PKEVENT Done, int Reason, int Mode, int Alertable,
                                      LARGE_INTEGER *Timeout)
{
    CHECK(PoolLive == 1 && RdcuEhciJobs == 1 && (Done->Signalled || Pending),
          "wait uses live completion storage");
    CHECK(Reason == Executive && Mode == KernelMode && !Alertable && Timeout != NULL,
          "nonalertable kernel wait with timeout");
    CHECK_EQ(Timeout->QuadPart, -(LONGLONG)(WaitLeft * 10000UL), "wait for the remaining budget");
    if (Done->Signalled) {
        return STATUS_SUCCESS;
    }
    Waits++;
    if (EarlyReturns > 0) {
        EarlyReturns--;
        return (NTSTATUS)-1;
    }
    if (NeverComplete) {
        return STATUS_TIMEOUT;
    }
    CompleteWrite();
    return STATUS_SUCCESS;
}

static NTSTATUS KeDelayExecutionThread(int Mode, int Alertable, LARGE_INTEGER *Due)
{
    CHECK(Mode == KernelMode && !Alertable && Due->QuadPart == -10000, "yield 1 ms");
    CHECK(PoolLive == 1 && RdcuEhciJobs == 1 && !Complete, "request stays live between waits");
    Clock += DelayMs;
    WaitLeft = DelayMs < WaitLeft ? WaitLeft - DelayMs : 0;
    Delays++;
    return STATUS_SUCCESS;
}

static ULONG RdcuEhciCfgHeader(ULONG Bus, ULONG Dev, ULONG Fn, UCHAR *Header, ULONG Size)
{
    CHECK(Bus == 4 && Dev == 9 && Fn == 1 && (Size == 8 || Size == 0x14),
          "read the controller's PCI header");
    if (ReadsUntilGone == 0) {
        return 0;
    }
    if (ReadsUntilGone > 0) {
        ReadsUntilGone--;
    }
    memset(Header, 0, Size);
    Header[0] = (UCHAR)PciIdentity;
    Header[1] = (UCHAR)(PciIdentity >> 8);
    Header[2] = (UCHAR)(PciIdentity >> 16);
    Header[3] = (UCHAR)(PciIdentity >> 24);
    memcpy(Header + 4, Command, sizeof(Command));
    if (Size >= 0x14) {
        unsigned int i;

        for (i = 0; i < 4; i++) {
            Header[0x10 + i] = (UCHAR)(Bar >> (8 * i));
        }
    }
    /* The returned header is already stale when the host write is admitted. */
    if (CompleteAfterRead) {
        CompleteAfterRead = 0;
        CompleteWrite();
        Pending = NeverComplete = 0;
        if (RepairBar) {
            ExpectedOffset = 0x10;
            ExpectedLength = 4;
            Expected[0] = 0;
            Expected[1] = 0x10;
            Expected[2] = 0xBC;
            Expected[3] = 0xFA;
            PciCount = 4;
        } else {
            ExpectedOffset = 4;
            ExpectedLength = 1;
            Expected[0] = 3;
            Expected[1] = 0;
            PciCount = 1;
        }
    }
    return Size;
}

static ULONG RawRead(UCHAR Bus, UCHAR Dev, UCHAR Fn, UCHAR *Header, ULONG Size)
{
    return RdcuEhciCfgHeader(Bus, Dev, Fn, Header, Size);
}

static const char *TypeName(ULONG Type)
{
    (void)Type;
    return "EHCI";
}

static ULONG HalSetBusDataByOffset(int Space, ULONG Bus, ULONG Slot, PVOID Buffer, ULONG Offset, ULONG Length)
{
    HalCalls++;
    CHECK(Space == PCIConfiguration && Bus == 4 && Slot == 41, "NT HAL PCI address");
    CHECK(Buffer == Payload && Offset == ExpectedOffset && Length == ExpectedLength, "NT HAL write parameters");
    return Length;
}

#define EHCI_OWNED_MAX RDCU_EHCI_OWNED_MAX
#define DIRQL 3

static RDCU_EHCI_OWNED Owned;
static ULONG OwnedLen[EHCI_OWNED_MAX];
static volatile LONG OwnedPorts[EHCI_OWNED_MAX];
static int OwnedLock;
static unsigned int PortReads, PortWrites;
static UCHAR PortBytes[32];

static void KeAcquireSpinLock(int *lock, KIRQL *old)
{
    CHECK(Irql <= DISPATCH_LEVEL && !*lock, "take the port table lock below DIRQL");
    *old = Irql;
    Irql = DISPATCH_LEVEL;
    *lock = 1;
}

static void KeReleaseSpinLock(int *lock, KIRQL old)
{
    CHECK(*lock && Irql == DISPATCH_LEVEL, "release the port table lock");
    *lock = 0;
    Irql = old;
}

static RDCU_U32 PortRead(ULONG_PTR port, ULONG size)
{
    RDCU_U32 value = 0;
    ULONG i;

    CHECK(port >= 0x1000 && port + size <= 0x1020, "fake port read is in range");
    PortReads++;
    for (i = 0; i < size; i++) {
        value |= (RDCU_U32)PortBytes[port - 0x1000 + i] << (8 * i);
    }
    return value;
}

static void PortWrite(ULONG_PTR port, ULONG size, RDCU_U32 value)
{
    ULONG i;

    CHECK(port >= 0x1000 && port + size <= 0x1020, "fake port write is in range");
    PortWrites++;
    for (i = 0; i < size; i++) {
        PortBytes[port - 0x1000 + i] = (UCHAR)(value >> (8 * i));
    }
}

#define READ_PORT_UCHAR(p) ((UCHAR)PortRead((ULONG_PTR)(p), 1))
#define READ_PORT_USHORT(p) ((RDCU_U16)PortRead((ULONG_PTR)(p), 2))
#define READ_PORT_ULONG(p) PortRead((ULONG_PTR)(p), 4)
#define WRITE_PORT_UCHAR(p, v) PortWrite((ULONG_PTR)(p), 1, (v))
#define WRITE_PORT_USHORT(p, v) PortWrite((ULONG_PTR)(p), 2, (v))
#define WRITE_PORT_ULONG(p, v) PortWrite((ULONG_PTR)(p), 4, (v))

#include "test_ehcipci_window.inc"
#include "ehci_pci_write.h"

static void WindowCase(void)
{
    struct RdcuHost host[4];
    RDCU_EHCI_EXT fdo[4];
    ULONG mmio[8];
    UCHAR *bytes = (UCHAR *)mmio;
    ULONG i;
    ULONG slot;

    memset(host, 0, sizeof(host));
    memset(fdo, 0, sizeof(fdo));
    memset(mmio, 0x12, sizeof(mmio));
    memset(PortBytes, 0x34, sizeof(PortBytes));
    for (i = 0; i < 4; i++) {
        host[i].Number = i;
        host[i].Fdo = &fdo[i];
        if (i < 2) {
            fdo[i].WinKind = RDCU_WINDOW_MEMORY;
            host[i].Window = &mmio[1 + 4 * i];
            host[i].WindowLen = 8;
        } else {
            fdo[i].WinKind = RDCU_WINDOW_IO;
            fdo[i].MmioRaw = 0x1000 + 16 * (i - 2);
            fdo[i].MmioLen = 16;
            slot = RdcuEhciOwnedAddKind(&Owned, fdo[i].MmioRaw, RDCU_WINDOW_IO);
            CHECK(slot != 0, "claim the fixture port window");
            OwnedLen[slot - 1] = 16;
            OwnedPorts[slot - 1] = (LONG)RdcuEhciPackPortWindow(fdo[i].MmioRaw, 16);
        }
    }
    RdcuEhciOsWindowClose(NULL, TRUE);
    host[1].Number = EHCI_OWNED_MAX;
    RdcuEhciOsWindowClose(&host[1], TRUE);
    host[1].Number = 1;
    RdcuEhciOsWindowClose(&host[0], TRUE);
    RdcuEhciOsWindowClose(&host[0], TRUE);
    RdcuEhciOsWindowClose(&host[2], TRUE);
    for (Irql = PASSIVE_LEVEL; Irql <= DIRQL; Irql++) {
        CHECK(RdcuSvcRegRead8(bytes, 4) == 0xFF && RdcuSvcRegRead16(bytes, 10) == 0xFFFF &&
              RdcuSvcRegRead32(bytes, 8) == 0xFFFFFFFFUL,
              "closed MMIO reads return all ones at every width");
        RdcuSvcRegWrite8(bytes, 4, 0);
        RdcuSvcRegWrite16(bytes, 6, 0);
        RdcuSvcRegWrite32(bytes, 8, 0);
        CHECK(mmio[1] == 0x12121212UL && mmio[2] == 0x12121212UL,
              "closed MMIO writes leave memory untouched at every width");
        CHECK(RdcuSvcRegRead8(bytes + 3, 0) == 0x12 && RdcuSvcRegRead8(bytes, 12) == 0x12 &&
              RdcuSvcRegRead32(host[1].Window, 0) == 0x12121212UL,
              "MMIO neighbours and the other controller stay readable");
        CHECK(RdcuSvcRegRead16(bytes, 3) == 0xFFFF && RdcuSvcRegRead16(bytes, 11) == 0xFFFF,
              "MMIO accesses crossing either edge are refused");
        RdcuSvcRegWrite8(bytes, 12, 0x56);
        CHECK_EQ(bytes[12], 0x56, "the first byte past the closed MMIO range is writable");
        bytes[12] = 0x12;

        CHECK(RdcuSvcIoIn8(0x1000) == 0xFF && RdcuSvcIoIn16(0x100E) == 0xFFFF &&
              RdcuSvcIoIn32(0x100C) == 0xFFFFFFFFUL, "closed ports read all ones at every width");
        RdcuSvcIoOut8(0x1000, 0);
        RdcuSvcIoOut16(0x100E, 0);
        RdcuSvcIoOut32(0x100C, 0);
        CHECK(!PortWrites, "closed ports issue no hardware write");
        CHECK_EQ(RdcuSvcIoIn16(0x100F), 0xFFFF, "a port access crossing the edge is refused");
        CHECK_EQ(RdcuSvcIoIn8(0x1010), 0x34, "the adjacent controller's first port remains readable");
    }

    Irql = PASSIVE_LEVEL;
    CHECK(PortReads == DIRQL + 1 && !PortRefusedLogs,
          "a closed port issues no hardware read and never logs a missing window");
    RdcuEhciOsWindowClose(&host[0], FALSE);
    RdcuEhciOsWindowClose(&host[0], FALSE);
    RdcuSvcRegWrite32(host[0].Window, 0, 0x12345678UL);
    CHECK_EQ(RdcuSvcRegRead32(host[0].Window, 0), 0x12345678UL, "MMIO works again after opening");
    CHECK_EQ(RdcuSvcIoIn8(0x1000), 0xFF, "opening MMIO leaves the other closed window closed");
    RdcuEhciOsWindowClose(&host[2], FALSE);
    RdcuSvcIoOut16(0x100E, 0x5678);
    CHECK(RdcuSvcIoIn16(0x100E) == 0x5678 && PortWrites == 1, "ports work again after opening");

    CHECK_EQ(RdcuSvcIoIn8(0x1020), 0xFF, "an unowned port is refused");
    CHECK_EQ(PortRefusedLogs, 1, "the ordinary unowned-port diagnostic still works");
}

static void WriteCase(RDCU_HOST *Host, ULONG Offset, ULONG Length, int Async,
                      NTSTATUS Status, ULONG_PTR Count, RDCU_STATUS Want, RDCU_U32 Bytes)
{
    RDCU_U32 moved = 99;
    int calls = Calls, waits = Waits, frees = Frees;

    ExpectedOffset = Offset;
    ExpectedLength = Length;
    memcpy(Expected, Payload, Length);
    WaitLeft = 100;
    Pending = Async;
    PciStatus = Status;
    PciCount = Count;
    CHECK_EQ(RdcuSvcPciWrite(Host, Offset, Payload, Length, &moved), Want, "write service status");
    CHECK_EQ(moved, Bytes, "write service actual byte count");
    CHECK(Calls == calls + 1 && Waits == waits + Async && Frees == frees + 1, "complete and free exactly once");
}

static void TimeoutCase(RDCU_HOST *Host, int Early)
{
    RDCU_U32 moved = 99;
    int calls = Calls, waits = Waits, delays = Delays, frees = Frees;

    ExpectedOffset = 0x04;
    ExpectedLength = 2;
    memcpy(Expected, Payload, ExpectedLength);
    PciStatus = STATUS_SUCCESS;
    PciCount = 2;
    Driver.DriverUnload = Unload;
    Pending = NeverComplete = 1;
    EarlyReturns = Early ? 2 : 0;
    Clock = (ULONG)-30;
    DelayMs = 60;
    WaitLeft = 100;
    CHECK_EQ(RdcuSvcPciWrite(Host, 0x04, Payload, 2, &moved), RDCU_E_TIMEOUT, "pending write times out");
    CHECK(moved == 0 && Calls == calls + 1 && Waits == waits + (Early ? 3 : 1) &&
          Delays == delays + (Early ? 2 : 0), "early returns cannot extend the deadline");
    CHECK(!Complete && Frees == frees && PoolLive == 1 && Host->Fdo->Pdo->Refs == 1 &&
          Host->Fdo->Self->Refs == 1 && RdcuEhciJobs == 1, "timeout retains IRP, buffer and device lifetimes");
    CHECK(Driver.DriverUnload == NULL, "late completion code stays loaded");

    CHECK_EQ(RdcuSvcPciWrite(Host, 0x04, Payload, 2, &moved), RDCU_E_BUSY, "no overlapping write after timeout");
    CHECK(Calls == calls + 1 && moved == 0, "no second request sent");
    Command[0] = 0;
    CHECK_EQ(RdcuSvcBusMasterOff(Host), RDCU_E_IO, "pending write prevents a bus-master proof");

    ReadsUntilGone = 1;
    CHECK_EQ(RdcuSvcBusMasterOff(Host), RDCU_E_IO,
             "a busy fence write refuses proof before reaching the gone second read");
    ReadsUntilGone = 0;
    CHECK_EQ(RdcuSvcBusMasterOff(Host), RDCU_E_IO,
             "a gone first read cannot prove a fence while an older write is pending");
    CHECK_EQ(Calls, calls + 1, "gone handling sends no overlapping request");
    ReadsUntilGone = -1;

    Payload[0] ^= 0xFF;
    CompleteWrite();
    Payload[0] ^= 0xFF;
    CHECK(Frees == frees + 1 && PoolLive == 0 && !Host->Fdo->Pdo->Refs &&
          !Host->Fdo->Self->Refs && RdcuEhciJobs == 0 && !Host->Fdo->PciWriteActive,
          "late completion releases exactly once and admits the next write");
    NeverComplete = 0;
    WriteCase(Host, 0x04, 2, 0, STATUS_SUCCESS, 2, RDCU_OK, 2);
}

static void FenceTimeoutCase(RDCU_HOST *Host)
{
    int calls = Calls, waits = Waits, frees = Frees;

    ExpectedOffset = 4;
    ExpectedLength = 1;
    Expected[0] = 0;
    Expected[1] = 0;
    Command[0] = 0; /* a read alone would prove a clear BME */
    PciStatus = STATUS_SUCCESS;
    PciCount = 1;
    Pending = NeverComplete = 1;
    Clock = (ULONG)-30;
    DelayMs = 60;
    WaitLeft = 100;
    CHECK_EQ(RdcuSvcBusMasterOff(Host), RDCU_E_IO, "the fence's own write times out");
    CHECK(Calls == calls + 1 && Waits == waits + 1 && Frees == frees &&
          Host->Fdo->PciWriteActive && Host->Fdo->Pdo->Refs == 1 &&
          Host->Fdo->Self->Refs == 1 && !Complete && PoolLive == 1 && RdcuEhciJobs == 1,
          "timed-out fence retains the request and references");
    CompleteWrite();
    CHECK(Frees == frees + 1 && PoolLive == 0 && !Host->Fdo->Pdo->Refs &&
          !Host->Fdo->Self->Refs && RdcuEhciJobs == 0 && !Host->Fdo->PciWriteActive,
          "late fence completion releases exactly once");

    ReadsUntilGone = 0;
    CHECK_EQ(RdcuSvcBusMasterOff(Host), RDCU_OK, "a gone function with no pending write proves the fence");
    CHECK_EQ(Calls, calls + 1, "a gone first read sends no request");

    ReadsUntilGone = 1;
    Pending = NeverComplete = 0;
    Command[0] = 4;
    CHECK_EQ(RdcuSvcBusMasterOff(Host), RDCU_OK, "a gone read after a completed write proves the fence");
    CHECK(Calls == calls + 2 && Frees == frees + 2, "the completed request was released");
    ReadsUntilGone = -1;
}

static void FenceIdentityCase(RDCU_HOST *Host)
{
    int calls = Calls;

    Host->Fdo->PciKnown = TRUE;
    Host->Fdo->PciId = PciIdentity;
    Command[0] = Command[1] = 0xFF;
    CHECK_EQ(RdcuSvcBusMasterOff(Host), RDCU_E_IO,
             "Command FFFFh under our own identity does not prove a DMA fence");
    CHECK_EQ(Calls, calls, "unreadable Command sends no write");

    PciIdentity ^= 0x10000UL;
    Command[0] = 7;
    Command[1] = 0;
    ExpectedOffset = 4;
    ExpectedLength = 1;
    Expected[0] = 3;
    CHECK_EQ(RdcuSvcBusMasterOff(Host), RDCU_OK, "a replacement proves our function is gone");
    CHECK_EQ(Calls, calls, "the DMA fence writes nothing to the replacement");

    calls = Calls;
    PciIdentity = 0xFFFFFFFFUL;
    CHECK_EQ(RdcuSvcBusMasterOff(Host), RDCU_OK, "an all-ones identity proves our function is gone");
    ReadsUntilGone = 0;
    CHECK_EQ(RdcuSvcBusMasterOff(Host), RDCU_OK, "no PCI data proves our function is gone");
    CHECK_EQ(Calls, calls, "a missing function sends no write");
    ReadsUntilGone = -1;
    PciIdentity = Host->Fdo->PciId;
}

static void LateInterruptMaskCase(RDCU_HOST *Host, int Wake)
{
    RDCU_U32 moved;
    UCHAR disable = 4;  /* Bit 10 in the Command high byte. */
    int calls = Calls;

    Host->Fdo->WinKind = RDCU_WINDOW_MEMORY;
    Host->Fdo->PciKnown = Host->Fdo->StartHeaderValid = TRUE;
    Host->Fdo->PciId = 0x86;
    Host->Fdo->StartBar0 = 0xFABC1000UL;
    Host->Fdo->StartCmd = 6;
    Bar = 0;
    Command[0] = Wake ? 0 : 7;
    Command[1] = 0;
    ApplyWrite = 1;
    ExpectedOffset = 5;
    ExpectedLength = 1;
    Expected[0] = disable;
    PciCount = 1;
    PciStatus = STATUS_SUCCESS;
    Pending = NeverComplete = 1;
    WaitLeft = 100;
    CHECK_EQ(RdcuSvcPciWrite(Host, 5, &disable, 1, &moved), RDCU_E_TIMEOUT,
             "the PDO still owns the core's high-byte write");
    CHECK(Host->Fdo->PciWriteActive && Command[1] == 0,
          "the first read will see Interrupt Disable clear");
    RepairBar = Wake;
    CompleteAfterRead = 1;
    if (Wake) {
        CHECK(HeaderCheck(Host->Fdo, TRUE) == EHCI_HEADER_GOOD, "D0 verifies the repaired BAR, decode and BME");
        CHECK(Command[0] == 6 && Bar == Host->Fdo->StartBar0 && Calls == calls + 3,
              "D0 repaired the PCI window through the PDO");
    } else {
        CHECK_EQ(RdcuSvcBusMasterOff(Host), RDCU_OK, "the DMA fence verifies BME clear");
        CHECK(Command[0] == 3 && Calls == calls + 2, "the DMA fence writes through the PDO");
    }
    CHECK(Command[1] == disable && !Host->Fdo->PciWriteActive && !PoolLive,
          "the late core Interrupt Disable write survives the host repair or fence");
    ApplyWrite = 0;
}

int main(void)
{
    RDCU_EHCI_EXT fdo;
    struct RdcuHost host;
    RDCU_U32 moved;
    DEVICE_OBJECT pdo = { 3, 0 }, self = { 0, 0 };
    int calls;

    WindowCase();

    /* Use the fixture's PCI device object for every 9x write. */
    memset(&fdo, 0, sizeof(fdo));
    memset(&host, 0, sizeof(host));
    fdo.Host = &host;
    fdo.Self = &self;
    PciPdo = &pdo;
    fdo.HcType = RDCU_EHCI_HC_EHCI;
    fdo.Pdo = PciPdo;
    host.Fdo = &fdo;
    host.Bus = 4;
    host.Dev = 9;
    host.Fn = 1;
    fdo.PciBus = 4;
    fdo.PciDev = 9;
    fdo.PciFn = 1;
    Vmm = 1;
    WriteCase(&host, 0x6B, 1, 0, 0, 1, RDCU_OK, 1);
    WriteCase(&host, 0x6A, 1, 1, 0, 1, RDCU_OK, 1);
    WriteCase(&host, 0x6C, 4, 1, 0, 4, RDCU_OK, 4);
    WriteCase(&host, 0x6C, 4, 0, 0, 3, RDCU_E_SHORT, 3);
    WriteCase(&host, 0x6B, 1, 1, 0, 0, RDCU_E_SHORT, 0);
    WriteCase(&host, 0x6B, 1, 1, STATUS_NOT_SUPPORTED, 1, RDCU_E_IO, 0);
    WriteCase(&host, 0x6B, 1, 0, 0, 0xC0000002UL, RDCU_E_IO, 0);

    WriteCase(&host, 0x6B, 1, 1, 0, (ULONG_PTR)-1, RDCU_E_PCI_UNCOUNTED, 0);
    WriteCase(&host, 0x6C, 4, 0, 0, (ULONG_PTR)-1, RDCU_E_PCI_UNCOUNTED, 0);

    {
        int waits = Waits, delays = Delays, frees = Frees;
        EarlyReturns = 1;
        DelayMs = 7;
        WaitLeft = 100;
        Pending = 1;
        CHECK_EQ(RdcuSvcPciWrite(&host, 0x6C, Payload, 4, &moved),
                 RDCU_E_PCI_UNCOUNTED, "an unsatisfied return retries to actual completion");
        CHECK(Waits == waits + 2 && Delays == delays + 1 && Frees == frees + 1,
              "early return neither releases the request nor consumes the full budget");
    }
    TimeoutCase(&host, 0);
    TimeoutCase(&host, 1);
    FenceTimeoutCase(&host);

    calls = Calls;
    Irql = DISPATCH_LEVEL;
    CHECK_EQ(RdcuSvcPciWrite(&host, 0x6B, Payload, 1, &moved), RDCU_E_REFUSED, "do not wait above PASSIVE_LEVEL");
    CHECK_EQ(moved, 0, "no bytes at high IRQL");
    Irql = PASSIVE_LEVEL;
    NoMemory = 1;
    CHECK_EQ(RdcuSvcPciWrite(&host, 0x6B, Payload, 1, &moved), RDCU_E_NOMEM, "IRP allocation failure");
    CHECK_EQ(moved, 0, "no bytes on allocation failure");
    NoMemory = 2;
    CHECK_EQ(RdcuSvcPciWrite(&host, 0x6B, Payload, 1, &moved), RDCU_E_NOMEM, "context allocation failure");
    NoMemory = 0;
    CHECK_EQ(RdcuSvcPciWrite(&host, 0x6B, NULL, 1, &moved), RDCU_E_PARAM, "null buffer");
    CHECK_EQ(RdcuSvcPciWrite(&host, 0x6B, Payload, 0, &moved), RDCU_E_PARAM, "zero length");
    CHECK_EQ(RdcuSvcPciWrite(&host, 256, Payload, 1, &moved), RDCU_E_PARAM, "offset out of range");
    CHECK_EQ(RdcuSvcPciWrite(&host, 255, Payload, (ULONG)-1, &moved), RDCU_E_PARAM, "offset plus length overflow");
    CHECK(Calls == calls && PoolLive == 0 && !fdo.PciWriteActive && moved == 0,
          "early failure leaves no IRP or reservation");

    ExpectedOffset = 0x10;
    ExpectedLength = 4;
    Expected[0] = 0x00;
    Expected[1] = 0x10;
    Expected[2] = 0xBC;
    Expected[3] = 0xFA;
    PciCount = (ULONG_PTR)-1;
    WaitLeft = 100;
    RdcuEhciCfgWrite(&fdo, ExpectedOffset, 0xFABC1000UL, ExpectedLength);
    calls++;
    CHECK_EQ(Calls, calls, "D0 header repair uses the PCI PDO");

    ApplyWrite = 1;
    Command[0] = 7;
    ExpectedOffset = 4;
    ExpectedLength = 1;
    Expected[0] = 3;
    CHECK_EQ(RdcuSvcBusMasterOff(&host), RDCU_OK, "fence verifies the uncounted Command write");
    calls++;
    CHECK(Calls == calls && Command[0] == 3, "fence uses the PDO and clears bus mastering");
    ApplyWrite = 0;

    FenceIdentityCase(&host);
    LateInterruptMaskCase(&host, 0);
    LateInterruptMaskCase(&host, 1);
    calls = Calls;
    CHECK_EQ(HalCalls, 0, "no HAL write on 9x EHCI");

    ExpectedOffset = 0x6B;
    ExpectedLength = 1;
    fdo.HcType = RDCU_EHCI_HC_UHCI;
    CHECK_EQ(RdcuSvcPciWrite(&host, 0x6B, Payload, 1, &moved), RDCU_OK, "VMM companions use HAL");
    fdo.HcType = RDCU_EHCI_HC_EHCI;
    Vmm = 0;
    CHECK_EQ(RdcuSvcPciWrite(&host, 0x6B, Payload, 1, &moved), RDCU_OK, "NT still uses HAL");
    CHECK_EQ(moved, 1, "NT HAL count preserved");
    CHECK_EQ(HalCalls, 2, "both HAL routes exercised");
    CHECK_EQ(Calls, calls, "HAL routes send no IRP");
    printf("test_ehcipci: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
