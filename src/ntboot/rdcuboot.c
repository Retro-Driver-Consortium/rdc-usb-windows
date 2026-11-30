/*
 * rdcuboot.c - rdcuboot.sys, the boot piece of NT 3.1 to 4.0's driver disk
 * under rdc-winwdm (design record 0068, section 3.1; roadmap task 19.5):
 * a plain NT driver with no controller and no class logic, which
 *   - carries the hosted images as RCDATA resources of its own image and
 *     offers them to WDMHOST.SYS on rdc-winwdm's provider device (its
 *     design record 0035, W1; rdcubtp.h restates the protocol);
 *   - carries the key list (RCDATA RDCUKEYS, made at build time by the
 *     installer's own INF reader, rdcukeys.c) and, in a late start only,
 *     writes what of it is missing (section 3.1, item 4);
 *   - meets the host in either order of the two starts (section 3.3),
 *     loading it only in a late start where it is not there;
 *   - at a boot start, sets Kbdclass's and Mouclass's ConnectMultiplePorts
 *     to 1 (question 1698);
 *   - after a late start, hands the PS/2 keyboard's class connection to
 *     the hosted keyboard port (section 4).
 * Every decision is the pure part's (rdcubtp.c), which the build host's
 * suite tests; this file does the kernel calls it answers.
 *
 * From WINUSB 1.4 (its NT line, as it stood at 1.3), through this
 * repository's src/nt (docs/legal-provenance.md, "The NT driver disk's
 * boot piece"): KernelPtr, ImageOf, ClassConnect, ScanPort and FindLent
 * from its src/ntinput.c (blob 36ee066a363595c74fdbb7f66d080b62394aad81,
 * as src/nt/ntinput.c carries them), and ImportedImage, IsImage and
 * ImageExport from its src/ntos.c (blob
 * 4250159b8e45941de4d846f78345eff6f808b798, as src/nt/ntos.c carries
 * them), each adapted where this file says so. The rest is written here.
 *
 * The undocumented reads are design record 0008's (its section 5), kept
 * to the keyboard's lending after a late start: a port device's extension
 * scanned for its class connection, and a loaded image found by its MZ
 * and PE headers below an address. No other internal is used.
 *
 * Imports only names NT 3.1, 3.5, 3.51 and 4.0 all export
 * (scripts/imports/rdcuboot.sys-x86.allow, held to them by
 * scripts/check-ntboot.py); ObReferenceObjectByName and IoDriverObjectType,
 * which NT 3.x lacks, are looked up at run time.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <ntddk.h>
#include <ntddkbd.h>
#include <kbdmou.h>
#include "rdcubtp.h"

/* One binary for NT 3.1 to 4.0: the NT 4.0 DDK's headers route these to
   entry points NT 3.1 lacks (src/nt/ntdrv.h does the same). */
#undef KeAcquireSpinLock
#undef KeReleaseSpinLock
#undef ObDereferenceObject
#undef IoCallDriver
#undef IoCompleteRequest
#ifdef ExAllocatePool
#undef ExAllocatePool
#endif
#ifdef ExFreePool
#undef ExFreePool
#endif
__declspec(dllimport) VOID NTAPI KeAcquireSpinLock(PKSPIN_LOCK SpinLock, PKIRQL OldIrql);
__declspec(dllimport) VOID NTAPI KeReleaseSpinLock(PKSPIN_LOCK SpinLock, KIRQL NewIrql);
__declspec(dllimport) LONG NTAPI ObDereferenceObject(PVOID Object);
__declspec(dllimport) NTSTATUS NTAPI IoCallDriver(PDEVICE_OBJECT DeviceObject, PIRP Irp);
__declspec(dllimport) VOID NTAPI IoCompleteRequest(PIRP Irp, CCHAR PriorityBoost);
__declspec(dllimport) PVOID NTAPI ExAllocatePool(POOL_TYPE PoolType, ULONG NumberOfBytes);
__declspec(dllimport) VOID NTAPI ExFreePool(PVOID P);

/* Exported by every NT from 3.1 (docs/gap-analysis/usbnt-exports.csv),
   declared by no header of the NT 4.0 DDK. */
NTSYSAPI NTSTATUS NTAPI ZwOpenSymbolicLinkObject(PHANDLE LinkHandle, ACCESS_MASK Access,
                                                POBJECT_ATTRIBUTES Attributes);
NTSYSAPI NTSTATUS NTAPI ZwQuerySymbolicLinkObject(HANDLE LinkHandle, PUNICODE_STRING Target,
                                                 PULONG ReturnedLength);
NTSYSAPI NTSTATUS NTAPI ZwLoadDriver(IN PUNICODE_STRING DriverServiceName);
NTSYSAPI NTSTATUS NTAPI ZwDeleteValueKey(IN HANDLE KeyHandle, IN PUNICODE_STRING ValueName);

#if !defined(_BASETSD_H_) && !defined(_WIN64)
typedef unsigned long ULONG_PTR;
typedef long LONG_PTR;
#endif

typedef NTSTATUS (NTAPI *OB_REF_NAME)(PUNICODE_STRING Name, ULONG Attributes, PACCESS_STATE Access,
                                      ACCESS_MASK Desired, POBJECT_TYPE Type, KPROCESSOR_MODE Mode,
                                      PVOID Context, PVOID *Object);

#define SERVICES      L"\\Registry\\Machine\\System\\CurrentControlSet\\Services"
#define HOST_SERVICE  SERVICES L"\\WDMHOST"
#define HOST_DEVICE   L"\\Device\\WdmHost"
#define KEYS_RES      "RDCUKEYS"
#define HOSTED_KBD    "rdcuhdu"     /* the HID minidriver's service (record 0068, section 4.3) */
#define LENT_TRIES    40            /* record 0008's: once a second */
#define HOST_WAIT_S   30            /* DriverEntry's longest wait for the host step */
#define HOST_FILE_MAX 0x800000UL    /* a WDMHOST.SYS candidate read whole, at most 8 MB */
#define LOG_BYTES     4096

static PDRIVER_OBJECT Me;
static PUCHAR ImageBase;
static ULONG ImageSize;
static const char *Keys;
static ULONG KeysLen;
static UNICODE_STRING OwnKey;       /* the service key, as DriverEntry was given it */
static WCHAR OwnKeyBuf[256];
static ULONG LendWanted = 1;        /* RdcUsbLendKeyboard */
static ULONG LateWaitS = RDCUB_LATE_WAIT_S; /* RdcUsbBootLateWaitS */
static int StartKind;
static int KeyboardMap;
static KEVENT HostDone;
static OB_REF_NAME RefByName;       /* NT 4.0 only */
static POBJECT_TYPE *DrvObjType;    /* NT 4.0 only */

static KSPIN_LOCK LogLock;
static CHAR LogBuf[LOG_BYTES];
static ULONG LogLen;

/* ------------------------------------------------------------------ */
/* Small helpers (no C run time)                                        */
/* ------------------------------------------------------------------ */

/* IRQL: any at which both buffers are resident (LogAdd and LogFlush call
   it under LogLock, at DISPATCH_LEVEL, on nonpaged buffers); takes no
   lock itself. */
static void Copy(void *To, const void *From, ULONG N)
{
    PUCHAR t = (PUCHAR)To;
    const UCHAR *f = (const UCHAR *)From;
    while (N--) *t++ = *f++;
}

/* IRQL: any; no lock held. */
static ULONG WLen(const WCHAR *S)
{
    ULONG n = 0;
    while (S[n]) n++;
    return n;
}

/* ASCII s[0..n) as UTF-16 into out (cap characters, room for the
   terminator): the characters written, or 0xFFFFFFFF where it does not fit.
   IRQL: any; no lock held. */
static ULONG Widen(const char *S, ULONG N, WCHAR *Out, ULONG Cap)
{
    ULONG i;
    if (N + 1 > Cap) return 0xFFFFFFFFUL;
    for (i = 0; i < N; i++) Out[i] = (WCHAR)(UCHAR)S[i];
    Out[N] = 0;
    return N;
}

/* ------------------------------------------------------------------ */
/* The log: DbgPrint, and the value Log of the piece's own key           */
/* ------------------------------------------------------------------ */

/* IRQL: <= DISPATCH_LEVEL; takes LogLock. */
static void LogAdd(const char *S, ULONG N)
{
    KIRQL old;
    KeAcquireSpinLock(&LogLock, &old);
    if (LogLen + N + 2 < LOG_BYTES) {
        Copy(LogBuf + LogLen, S, N);
        LogLen += N;
        LogBuf[LogLen++] = '\r';
        LogBuf[LogLen++] = '\n';
    }
    KeReleaseSpinLock(&LogLock, old);
}

/* A line: the text, then a value in hexadecimal where Hex is set, then a
   UTF-16 name where one is given. IRQL: PASSIVE_LEVEL; no lock held (it
   takes LogLock). */
static void Log(const char *Text, int Hex, ULONG Value, const WCHAR *Name, ULONG NameChars)
{
    static const char digits[] = "0123456789abcdef";
    CHAR line[200];
    ULONG n = 0, i;
    const char prefix[] = "rdcuboot: ";

    for (i = 0; prefix[i] && n < sizeof(line) - 1; i++) line[n++] = prefix[i];
    for (i = 0; Text[i] && n < sizeof(line) - 1; i++) line[n++] = Text[i];
    if (Hex && n + 11 < sizeof(line)) {
        line[n++] = ' ';
        line[n++] = '0';
        line[n++] = 'x';
        for (i = 0; i < 8; i++) line[n++] = digits[(Value >> (28 - 4 * i)) & 15];
    }
    if (Name != NULL && n < sizeof(line) - 2) {
        line[n++] = ' ';
        for (i = 0; i < NameChars && Name[i] && n < sizeof(line) - 1; i++)
            line[n++] = Name[i] < 0x80 ? (CHAR)Name[i] : '?';
    }
    line[n] = 0;
    DbgPrint("%s\n", line);
    LogAdd(line, n);
}

/* The log so far as the REG_SZ Log of the piece's own key, so that a
   reading finds it with the registry editor. IRQL: PASSIVE_LEVEL; no lock
   held (it takes LogLock). */
static void LogFlush(void)
{
    OBJECT_ATTRIBUTES oa;
    UNICODE_STRING name;
    HANDLE k;
    WCHAR *w;
    CHAR *snap;
    ULONG n, i;
    KIRQL old;

    /* The text taken under the lock into nonpaged memory, widened into
       paged memory once the lock is given back. */
    snap = (CHAR *)ExAllocatePool(NonPagedPool, LOG_BYTES);
    if (snap == NULL) return;
    w = (WCHAR *)ExAllocatePool(PagedPool, (LOG_BYTES + 1) * sizeof(WCHAR));
    if (w == NULL) {
        ExFreePool(snap);
        return;
    }
    KeAcquireSpinLock(&LogLock, &old);
    n = LogLen;
    Copy(snap, LogBuf, n);
    KeReleaseSpinLock(&LogLock, old);
    for (i = 0; i < n; i++) w[i] = (WCHAR)(UCHAR)snap[i];
    ExFreePool(snap);
    w[n] = 0;
    InitializeObjectAttributes(&oa, &OwnKey, OBJ_CASE_INSENSITIVE, NULL, NULL);
    if (NT_SUCCESS(ZwOpenKey(&k, KEY_WRITE, &oa))) {
        RtlInitUnicodeString(&name, L"Log");
        (void)ZwSetValueKey(k, &name, 0, REG_SZ, w, (n + 1) * sizeof(WCHAR));
        ZwClose(k);
    }
    ExFreePool(w);
}

/* ------------------------------------------------------------------ */
/* The images: the piece's own, and the kernel's exports                 */
/* ------------------------------------------------------------------ */

/* WINUSB 1.4's src/ntos.c IsImage, as src/nt/ntos.c carries it.
   IRQL: <= DISPATCH_LEVEL, the page given resident; no lock held. */
static int IsImage(const UCHAR *P)
{
    ULONG e;
    if (P[0] != 'M' || P[1] != 'Z') return 0;
    e = *(const ULONG *)(P + 0x3C);
    return e < 0x1000 - 4 && *(const ULONG *)(P + e) == 0x00004550;
}

/* Case-blind name compare. IRQL: any; no lock held. */
static int NameEqNoCase(const char *A, const char *B)
{
    while (*A != 0) {
        char a = *A++, b = *B++;
        if (a >= 'A' && a <= 'Z') a += 32;
        if (b >= 'A' && b <= 'Z') b += 32;
        if (a != b) return 0;
    }
    return *B == 0;
}

/* WINUSB 1.4's src/ntos.c ImportedImage, as src/nt/ntos.c carries it: the
   base of the module the piece's import from Dll resolved into. The import
   names are in the INIT section, so DriverEntry calls it.
   IRQL: PASSIVE_LEVEL (DriverEntry); no lock held. */
static UCHAR *ImportedImage(UCHAR *Mine, const char *Dll)
{
    UCHAR *pe = Mine + *(ULONG *)(Mine + 0x3C);
    UCHAR *imp, *p;
    ULONG i;

    if (*(ULONG *)(pe + 24 + 104) == 0) return NULL;
    for (imp = Mine + *(ULONG *)(pe + 24 + 104); *(ULONG *)(imp + 12) != 0; imp += 20) {
        if (NameEqNoCase((const char *)(Mine + *(ULONG *)(imp + 12)), Dll)) break;
    }
    if (*(ULONG *)(imp + 12) == 0) return NULL;
    p = (UCHAR *)(*(ULONG *)(Mine + *(ULONG *)(imp + 16)) & ~0xFFFUL);
    for (i = 0; i < 4096 && (ULONG)p >= 0x80000000UL; i++, p -= 0x1000) {
        if (!MmIsAddressValid(p)) break;
        if (IsImage(p)) return p;
    }
    return NULL;
}

/* WINUSB 1.4's src/ntos.c ImageExport, as src/nt/ntos.c carries it, its
   name compare written out. IRQL: PASSIVE_LEVEL; no lock held. */
static PVOID ImageExport(UCHAR *Base, const char *Name)
{
    UCHAR *pe, *ed;
    ULONG *names, *funcs, count, i;
    USHORT *ords;

    if (Base == NULL) return NULL;
    pe = Base + *(ULONG *)(Base + 0x3C);
    if (*(ULONG *)(pe + 24 + 96 + 4) == 0) return NULL;
    ed = Base + *(ULONG *)(pe + 24 + 96);
    count = *(ULONG *)(ed + 24);
    funcs = (ULONG *)(Base + *(ULONG *)(ed + 28));
    names = (ULONG *)(Base + *(ULONG *)(ed + 32));
    ords = (USHORT *)(Base + *(ULONG *)(ed + 36));
    for (i = 0; i < count; i++) {
        const char *a = (const char *)(Base + names[i]);
        const char *b = Name;
        while (*a && *a == *b) { a++; b++; }
        if (*a == 0 && *b == 0) return Base + funcs[ords[i]];
    }
    return NULL;
}

/* Reads N bytes at At where every page of them is resident (RdcubOwnBase's
   read). IRQL: <= DISPATCH_LEVEL; no lock held. */
static int ReadResident(void *Ctx, unsigned long At, void *Out, unsigned long N)
{
    (void)Ctx;
    if (N == 0 || !MmIsAddressValid((PVOID)At) || !MmIsAddressValid((PVOID)(At + N - 1))) return 0;
    Copy(Out, (const void *)At, N);
    return 1;
}

/* The piece's own image (RdcubOwnBase): DriverStart, which NT 3.51 and 4.0
   leave 0 for a boot driver until its DriverEntry returns, else the image
   below this code. Its size is the PE header's SizeOfImage. IRQL:
   PASSIVE_LEVEL (DriverEntry); no lock held. */
static int OwnImage(PDRIVER_OBJECT Drv)
{
    int how = 0;
    ULONG base = RdcubOwnBase((ULONG)(ULONG_PTR)Drv->DriverStart, (ULONG)(ULONG_PTR)OwnImage, 1024, ReadResident, NULL, &how);

    if (base == 0) return 0;
    ImageBase = (UCHAR *)(ULONG_PTR)base;
    ImageSize = *(ULONG *)(ImageBase + *(ULONG *)(ImageBase + 0x3C) + 0x50);
    Log(how == RDCUB_OWN_START ? "its own image from DriverStart at" : "its own image found below its code (DriverStart not an image) at",
        1, base, NULL, 0);
    return 1;
}

/* ------------------------------------------------------------------ */
/* The provider (rdc-winwdm's W1)                                       */
/* ------------------------------------------------------------------ */

/* The host borrows these bytes after DriverEntry, so the link keeps
   .rsrc nonpaged and non-discardable.
   The provider has no unload routine.
   IRQL: PASSIVE_LEVEL (the host sends it there); no lock held. */
static NTSTATUS Provide(RDCUB_IMAGE *Req, ULONG Length, KPROCESSOR_MODE Mode)
{
    CHAR res[9];
    const unsigned char *data;
    unsigned long size;
    ULONG i;

    if (Mode != KernelMode || Req == NULL || Length < sizeof(RDCUB_IMAGE)) return STATUS_INVALID_PARAMETER;
    for (i = 0; i < RDCUB_NAME_CHARS && Req->Name[i]; i++) ;
    if (i == RDCUB_NAME_CHARS) return STATUS_INVALID_PARAMETER;
    if (!RdcubResName(Req->Name, res, sizeof(res))) return STATUS_OBJECT_NAME_NOT_FOUND;
    if (NameEqNoCase(res, KEYS_RES)) return STATUS_OBJECT_NAME_NOT_FOUND;   /* the key list is no file */
    if (!RdcubResFind(ImageBase, ImageSize, RDCUB_RT_RCDATA, res, &data, &size)) return STATUS_OBJECT_NAME_NOT_FOUND;
    Req->Base = (void *)data;
    Req->Size = size;
    return STATUS_SUCCESS;
}

/* The provider device's requests: create and close succeed, the image
   request is answered, every other is refused. IRQL: PASSIVE_LEVEL (the
   I/O manager's dispatch); no lock held. */
static NTSTATUS Dispatch(PDEVICE_OBJECT Dev, PIRP Irp)
{
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(Irp);
    NTSTATUS st = STATUS_INVALID_DEVICE_REQUEST;

    (void)Dev;
    if (sp->MajorFunction == IRP_MJ_CREATE || sp->MajorFunction == IRP_MJ_CLOSE) {
        st = STATUS_SUCCESS;
    } else if (sp->MajorFunction == IRP_MJ_INTERNAL_DEVICE_CONTROL &&
               sp->Parameters.DeviceIoControl.IoControlCode == RDCUB_IOCTL_IMAGE) {
        st = Provide((RDCUB_IMAGE *)sp->Parameters.DeviceIoControl.Type3InputBuffer,
                     sp->Parameters.DeviceIoControl.InputBufferLength, Irp->RequestorMode);
    }
    Irp->IoStatus.Status = st;
    Irp->IoStatus.Information = 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return st;
}

/* ------------------------------------------------------------------ */
/* The registry                                                          */
/* ------------------------------------------------------------------ */

/* Whether the last key KeyPath made was made new (REG_CREATED_NEW_KEY),
   so holds no value yet. Set and read by DriverEntry's own calls alone. */
static ULONG LastFresh;

/* The key Root\Path (an ASCII path of Path[0..N), components split at
   '\'), each component made where Create is set; LastFresh says whether
   the last was made new. IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS KeyPath(const WCHAR *Root, const char *Path, ULONG N, BOOLEAN Create, HANDLE *Out)
{
    OBJECT_ATTRIBUTES oa;
    UNICODE_STRING u;
    WCHAR part[128];
    HANDLE cur, next;
    NTSTATUS st;
    ULONG i = 0, j, disp = 0;

    LastFresh = 0;
    RtlInitUnicodeString(&u, Root);
    InitializeObjectAttributes(&oa, &u, OBJ_CASE_INSENSITIVE, NULL, NULL);
    st = Create ? ZwCreateKey(&cur, KEY_ALL_ACCESS, &oa, 0, NULL, REG_OPTION_NON_VOLATILE, &disp)
                : ZwOpenKey(&cur, KEY_READ, &oa);
    if (!NT_SUCCESS(st)) return st;
    while (i < N) {
        for (j = i; j < N && Path[j] != '\\'; j++) ;
        if (j == i || Widen(Path + i, j - i, part, 128) == 0xFFFFFFFFUL) {
            ZwClose(cur);
            return STATUS_OBJECT_NAME_INVALID;
        }
        RtlInitUnicodeString(&u, part);
        InitializeObjectAttributes(&oa, &u, OBJ_CASE_INSENSITIVE, cur, NULL);
        st = Create ? ZwCreateKey(&next, KEY_ALL_ACCESS, &oa, 0, NULL, REG_OPTION_NON_VOLATILE, &disp)
                    : ZwOpenKey(&next, KEY_READ, &oa);
        ZwClose(cur);
        if (!NT_SUCCESS(st)) return st;
        cur = next;
        i = j + 1;
    }
    LastFresh = Create && disp == REG_CREATED_NEW_KEY;
    *Out = cur;
    return STATUS_SUCCESS;
}

/* A value read: its type and up to Cap bytes of its data. 1 read, 0
   absent, -1 another failure (a value too long included). IRQL:
   PASSIVE_LEVEL; no lock held. */
static int ValueRead(HANDLE K, const WCHAR *Name, ULONG *Type, void *Data, ULONG Cap, ULONG *Got)
{
    UCHAR buf[sizeof(KEY_VALUE_PARTIAL_INFORMATION) + 520];
    PKEY_VALUE_PARTIAL_INFORMATION v = (PKEY_VALUE_PARTIAL_INFORMATION)buf;
    UNICODE_STRING u;
    ULONG len = 0;
    NTSTATUS st;

    RtlInitUnicodeString(&u, Name);
    st = ZwQueryValueKey(K, &u, KeyValuePartialInformation, buf, sizeof(buf), &len);
    if (st == STATUS_OBJECT_NAME_NOT_FOUND) return 0;
    if (!NT_SUCCESS(st) || v->DataLength > Cap) return -1;
    *Type = v->Type;
    Copy(Data, v->Data, v->DataLength);
    *Got = v->DataLength;
    return 1;
}

/* Whether a value is there, of any type and size. A failure other than
   absence counts as there, so that nothing is written over it. IRQL:
   PASSIVE_LEVEL; no lock held. */
static int ValueThere(HANDLE K, PUNICODE_STRING Name)
{
    UCHAR buf[sizeof(KEY_VALUE_PARTIAL_INFORMATION) + 8];
    ULONG len = 0;
    return ZwQueryValueKey(K, Name, KeyValuePartialInformation, buf, sizeof(buf), &len) != STATUS_OBJECT_NAME_NOT_FOUND;
}

/* Whether a key holds a value of that name (Chars characters), told by
   enumerating the key's value names: the key list's names are data, the
   hosted drivers' values, which the piece never reads. 1 there, 0
   absent, -1 not known (a failure other than the end of the list), which
   writes nothing and is counted a failure, so that a boot start's
   pending mark stays. IRQL: PASSIVE_LEVEL; no lock held. */
static int NameThere(HANDLE K, const WCHAR *Name, ULONG Chars)
{
    UCHAR buf[sizeof(KEY_VALUE_BASIC_INFORMATION) + 200 * sizeof(WCHAR)];
    PKEY_VALUE_BASIC_INFORMATION v = (PKEY_VALUE_BASIC_INFORMATION)buf;
    ULONG index, len, c;
    NTSTATUS st;

    for (index = 0;; index++) {
        st = ZwEnumerateValueKey(K, index, KeyValueBasicInformation, buf, sizeof(buf), &len);
        if (st == STATUS_NO_MORE_ENTRIES) return 0;
        if (st == STATUS_BUFFER_OVERFLOW) continue;     /* a name longer than any of the list's */
        if (!NT_SUCCESS(st)) return -1;
        if (v->NameLength != Chars * sizeof(WCHAR)) continue;
        for (c = 0; c < Chars; c++) {
            WCHAR a = v->Name[c], b = Name[c];
            if (a >= 'a' && a <= 'z') a = (WCHAR)(a - 32);
            if (b >= 'a' && b <= 'z') b = (WCHAR)(b - 32);
            if (a != b) break;
        }
        if (c == Chars) return 1;
    }
}

/* One value of the key list, written where it is missing; in a key made
   new for it (Fresh), none is there. 1 written, 0 left (there already),
   -1 failed. IRQL: PASSIVE_LEVEL; no lock held. */
static int ValuePut(HANDLE K, const RDCUB_KEYLINE *L, ULONG Fresh)
{
    WCHAR name[80];
    UNICODE_STRING u;
    ULONG type, size, i, n;
    WCHAR *w = NULL;
    PVOID data;
    NTSTATUS st;

    if (Widen(L->Name, L->NameLength, name, 80) == 0xFFFFFFFFUL) return -1;
    if (!Fresh) {
        int there = NameThere(K, name, L->NameLength);
        if (there < 0) return -1;   /* not known: left, and counted a failure */
        if (there) return 0;
    }
    u.Buffer = name;
    u.Length = (USHORT)(L->NameLength * sizeof(WCHAR));
    u.MaximumLength = (USHORT)sizeof(name);
    if (L->Kind == RDCUB_KEY_DWORD) {
        type = REG_DWORD;
        data = (PVOID)&L->Dword;
        size = sizeof(ULONG);
    } else if (L->Kind == RDCUB_KEY_BINARY) {
        long got;
        w = (WCHAR *)ExAllocatePool(PagedPool, L->TextLength / 2 + 1);
        if (w == NULL) return -1;
        got = RdcubKeyBytes(L, (unsigned char *)w, L->TextLength / 2 + 1);
        if (got <= 0) {
            ExFreePool(w);
            return -1;
        }
        type = REG_BINARY;
        data = w;
        size = (ULONG)got;
    } else {
        w = (WCHAR *)ExAllocatePool(PagedPool, (L->TextLength + 2) * sizeof(WCHAR));
        if (w == NULL) return -1;
        for (i = 0; i < L->TextLength; i++) {
            /* REG_MULTI_SZ: its strings split at '|' (rdcubtp.h) */
            w[i] = (L->Kind == RDCUB_KEY_MULTI && L->Text[i] == '|') ? 0 : (WCHAR)(UCHAR)L->Text[i];
        }
        n = L->TextLength;
        w[n++] = 0;
        if (L->Kind == RDCUB_KEY_MULTI) w[n++] = 0;
        type = L->Kind == RDCUB_KEY_SZ ? REG_SZ : L->Kind == RDCUB_KEY_EXPAND ? REG_EXPAND_SZ : REG_MULTI_SZ;
        data = w;
        size = n * sizeof(WCHAR);
    }
    st = ZwSetValueKey(K, &u, 0, type, data, size);
    if (w != NULL) ExFreePool(w);
    return NT_SUCCESS(st) ? 1 : -1;
}

/* The key list written where missing (section 3.1, item 4; question
   1761). An existing key or value is left as it is. The failures counted:
   a key not made, a value not written, a line of no known form.
   IRQL: PASSIVE_LEVEL (DriverEntry); no lock held. */
static ULONG KeysWrite(void)
{
    RDCUB_KEYLINE line;
    unsigned long pos = 0;
    HANDLE k = NULL;
    ULONG keys = 0, made = 0, left = 0, failed = 0, fresh = 0;
    int r;

    while ((r = RdcubKeysNext(Keys, KeysLen, &pos, &line)) != 0) {
        if (r < 0) {
            Log("key list: a line of no known form at offset", 1, pos, NULL, 0);
            failed++;
            break;
        }
        if (line.Kind == RDCUB_KEY_KEY) {
            if (k != NULL) ZwClose(k);
            k = NULL;
            if (!NT_SUCCESS(KeyPath(SERVICES, line.Text, line.TextLength, TRUE, &k))) {
                k = NULL;
                failed++;
            } else {
                keys++;
                fresh = LastFresh;
            }
            continue;
        }
        if (k == NULL) continue;    /* its key failed: counted there */
        r = ValuePut(k, &line, fresh);
        if (r > 0) made++;
        else if (r == 0) left++;
        else failed++;
    }
    if (k != NULL) ZwClose(k);
    Log("key list: keys", 1, keys, NULL, 0);
    Log("key list: values written", 1, made, NULL, 0);
    Log("key list: values left as they were", 1, left, NULL, 0);
    Log("key list: failures", 1, failed, NULL, 0);
    return failed;
}

/* RdcUsbBootKeysPending under the piece's Parameters key (question 1761):
   Op -1 reads it (1 where it is the REG_DWORD 1, 0 where it is absent or
   another value, -1 where it could not be read), 1 sets it to 1, 0
   deletes it (1 done, 0 failed). The installer deletes it too when it
   writes its own keys (rdcu_inst_ntw.c). IRQL: PASSIVE_LEVEL
   (DriverEntry); no lock held. */
static int Pending(int Op)
{
    OBJECT_ATTRIBUTES oa;
    UNICODE_STRING u;
    HANDLE k, p;
    ULONG type = 0, value = 0, got = 0, one = 1, disp;
    int r = Op < 0 ? -1 : 0;

    InitializeObjectAttributes(&oa, &OwnKey, OBJ_CASE_INSENSITIVE, NULL, NULL);
    if (!NT_SUCCESS(ZwOpenKey(&k, KEY_ALL_ACCESS, &oa))) return r;
    RtlInitUnicodeString(&u, L"Parameters");
    InitializeObjectAttributes(&oa, &u, OBJ_CASE_INSENSITIVE, k, NULL);
    if (NT_SUCCESS(ZwCreateKey(&p, KEY_ALL_ACCESS, &oa, 0, NULL, REG_OPTION_NON_VOLATILE, &disp))) {
        RtlInitUnicodeString(&u, L"RdcUsbBootKeysPending");
        if (Op < 0) {
            r = ValueRead(p, L"RdcUsbBootKeysPending", &type, &value, sizeof(value), &got);
            if (r > 0) r = type == REG_DWORD && got == sizeof(ULONG) && value == 1;
        } else if (Op > 0) {
            r = NT_SUCCESS(ZwSetValueKey(p, &u, 0, REG_DWORD, &one, sizeof(one)));
        } else {
            r = NT_SUCCESS(ZwDeleteValueKey(p, &u));
        }
        ZwClose(p);
    }
    ZwClose(k);
    if (Op < 0 && r > 0) Log("key list: an earlier boot start's writing did not end whole; written again", 0, 0, NULL, 0);
    if (Op < 0 && r < 0) Log("key list: RdcUsbBootKeysPending not read", 0, 0, NULL, 0);
    return r;
}

/* Whether Services\WDMHOST\Drivers is there: 1 there, 0 absent, -1 not
   known (a failure other than absence). IRQL: PASSIVE_LEVEL (DriverEntry);
   no lock held. */
static int DriversKey(void)
{
    HANDLE k;
    NTSTATUS st = KeyPath(SERVICES, "WDMHOST\\Drivers", 15, FALSE, &k);
    if (NT_SUCCESS(st)) {
        ZwClose(k);
        return 1;
    }
    return st == STATUS_OBJECT_NAME_NOT_FOUND ? 0 : -1;
}

/* Kbdclass's and Mouclass's ConnectMultiplePorts set to 1 where it is
   not, at a boot start (question 1698), the value found logged.
   IRQL: PASSIVE_LEVEL (DriverEntry); no lock held. */
static void ClassPorts(void)
{
    static const char *const keys[] = { "Kbdclass\\Parameters", "Mouclass\\Parameters" };
    UNICODE_STRING u;
    HANDLE k;
    ULONG type = 0, value = 0, got = 0, one = 1, i, nlen;
    int r;

    for (i = 0; i < 2; i++) {
        for (nlen = 0; keys[i][nlen]; nlen++) ;
        if (!NT_SUCCESS(KeyPath(SERVICES, keys[i], nlen, TRUE, &k))) {
            Log(i == 0 ? "Kbdclass\\Parameters: not opened" : "Mouclass\\Parameters: not opened", 0, 0, NULL, 0);
            continue;
        }
        r = ValueRead(k, L"ConnectMultiplePorts", &type, &value, sizeof(value), &got);
        if (r < 0) {
            Log("ConnectMultiplePorts: not read, left", 0, 0, NULL, 0);
        } else if (RdcubCmpWanted(r > 0, r > 0 && type == REG_DWORD && got == sizeof(ULONG), value)) {
            RtlInitUnicodeString(&u, L"ConnectMultiplePorts");
            Log(r == 0 ? "ConnectMultiplePorts: absent, set to 1" : "ConnectMultiplePorts: set to 1, it was", r > 0, value,
                NULL, 0);
            if (!NT_SUCCESS(ZwSetValueKey(k, &u, 0, REG_DWORD, &one, sizeof(one))))
                Log("ConnectMultiplePorts: the write failed", 0, 0, NULL, 0);
        } else {
            Log("ConnectMultiplePorts: 1 already", 0, 0, NULL, 0);
        }
        ZwClose(k);
    }
}

/* RdcUsbBootLateWaitS (300) and RdcUsbLendKeyboard (1) from the
   piece's Parameters key, those defaults where absent or malformed.
   IRQL: PASSIVE_LEVEL (DriverEntry); no lock held. */
static void Settings(void)
{
    OBJECT_ATTRIBUTES oa;
    UNICODE_STRING u;
    HANDLE k, p;
    ULONG type = 0, value = 0, got = 0;

    InitializeObjectAttributes(&oa, &OwnKey, OBJ_CASE_INSENSITIVE, NULL, NULL);
    if (!NT_SUCCESS(ZwOpenKey(&k, KEY_READ, &oa))) return;
    RtlInitUnicodeString(&u, L"Parameters");
    InitializeObjectAttributes(&oa, &u, OBJ_CASE_INSENSITIVE, k, NULL);
    if (NT_SUCCESS(ZwOpenKey(&p, KEY_READ, &oa))) {
        if (ValueRead(p, L"RdcUsbLendKeyboard", &type, &value, sizeof(value), &got) > 0 && type == REG_DWORD &&
            got == sizeof(ULONG))
            LendWanted = value;
        if (ValueRead(p, L"RdcUsbBootLateWaitS", &type, &value, sizeof(value), &got) > 0 && type == REG_DWORD &&
            got == sizeof(ULONG))
            LateWaitS = value;
        ZwClose(p);
    }
    ZwClose(k);
}

/* ------------------------------------------------------------------ */
/* The host (record 0068, section 3.3)                                   */
/* ------------------------------------------------------------------ */

/* An internal request with an optional METHOD_NEITHER input, sent and
   waited for. IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS SendInternal(PDEVICE_OBJECT Dev, ULONG Code, PVOID In, ULONG InLength, ULONG_PTR *Info)
{
    KEVENT ev;
    IO_STATUS_BLOCK iosb;
    PIRP irp;
    NTSTATUS st;

    KeInitializeEvent(&ev, NotificationEvent, FALSE);
    iosb.Information = 0;
    irp = IoBuildDeviceIoControlRequest(Code, Dev, In, InLength, NULL, 0, TRUE, &ev, &iosb);
    if (irp == NULL) return STATUS_INSUFFICIENT_RESOURCES;
    st = IoCallDriver(Dev, irp);
    if (st == STATUS_PENDING) {
        KeWaitForSingleObject(&ev, Executive, KernelMode, FALSE, NULL);
        st = iosb.Status;
    }
    if (Info != NULL) *Info = iosb.Information;
    return st;
}

/* The host asked to host what it has not (rdc-winwdm's W2), its wait
   included; 1 where it succeeded or loaded some drivers.
   IRQL: PASSIVE_LEVEL (the piece's thread); no lock held. */
static int HostAsk(void)
{
    UNICODE_STRING u;
    PFILE_OBJECT fo;
    PDEVICE_OBJECT d;
    ULONG_PTR loaded = 0;
    NTSTATUS st;

    RtlInitUnicodeString(&u, HOST_DEVICE);
    st = IoGetDeviceObjectPointer(&u, FILE_READ_ATTRIBUTES, &fo, &d);
    if (!NT_SUCCESS(st)) {
        Log("host: its device not opened", 1, (ULONG)st, NULL, 0);
        return 0;
    }
    st = SendInternal(d, RDCUB_IOCTL_HOST, NULL, 0, &loaded);
    ObDereferenceObject(fo);
    if (st == STATUS_INVALID_DEVICE_REQUEST)
        Log("host: it has no boot request (a WDMHOST.SYS without rdc-winwdm's boot additions); nothing hosted", 0, 0,
            NULL, 0);
    else if (!NT_SUCCESS(st))
        Log("host: the request failed", 1, (ULONG)st, NULL, 0);
    /* A failed request may still have loaded some (the host counts each one). */
    if (NT_SUCCESS(st) || loaded != 0) Log("host: drivers loaded by the request", 1, (ULONG)loaded, NULL, 0);
    return NT_SUCCESS(st) || loaded != 0;
}

/* Whether a file holds a WDMHOST.SYS with rdc-winwdm's provider name in
   it, read whole. IRQL: PASSIVE_LEVEL; no lock held. */
static int HostFileGood(const WCHAR *Path)
{
    OBJECT_ATTRIBUTES oa;
    UNICODE_STRING u;
    IO_STATUS_BLOCK iosb;
    FILE_STANDARD_INFORMATION si;
    LARGE_INTEGER at;
    HANDLE h;
    PUCHAR b;
    ULONG size;
    int good = 0;

    RtlInitUnicodeString(&u, Path);
    InitializeObjectAttributes(&oa, &u, OBJ_CASE_INSENSITIVE, NULL, NULL);
    if (!NT_SUCCESS(ZwCreateFile(&h, GENERIC_READ | SYNCHRONIZE, &oa, &iosb, NULL, FILE_ATTRIBUTE_NORMAL,
                                 FILE_SHARE_READ, FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE,
                                 NULL, 0)))
        return 0;
    if (NT_SUCCESS(ZwQueryInformationFile(h, &iosb, &si, sizeof(si), FileStandardInformation)) &&
        si.EndOfFile.HighPart == 0 && si.EndOfFile.LowPart != 0 && si.EndOfFile.LowPart <= HOST_FILE_MAX) {
        size = si.EndOfFile.LowPart;
        b = (PUCHAR)ExAllocatePool(PagedPool, size);
        if (b != NULL) {
            at.LowPart = 0;
            at.HighPart = 0;
            if (NT_SUCCESS(ZwReadFile(h, NULL, NULL, NULL, &iosb, b, size, &at, NULL)) && iosb.Information == size)
                good = RdcubDriverImage(b, size) && RdcubHostKnowsProvider(b, size);
            ExFreePool(b);
        }
    }
    ZwClose(h);
    return good;
}

/* A REG_DWORD or REG_SZ written where missing. IRQL: PASSIVE_LEVEL; no
   lock held. */
static void PutIfMissing(HANDLE K, const WCHAR *Name, ULONG Type, PVOID Data, ULONG Size)
{
    UNICODE_STRING u;
    RtlInitUnicodeString(&u, Name);
    if (!ValueThere(K, &u)) (void)ZwSetValueKey(K, &u, 0, Type, Data, Size);
}

/* A late start with no host: Services\WDMHOST made where missing, with an
   ImagePath checked to hold a WDMHOST.SYS with rdc-winwdm's additions, and
   the host loaded (section 3.3). The candidates, in order: the ImagePath
   there already; WDMHOST.SYS in the folder of the piece's own ImagePath;
   the root of \Device\Floppy0 and of \Device\Floppy1. An ImagePath there
   that fails the check is replaced by the first candidate that passes;
   where none passes, nothing is written or loaded. 1 where the load
   succeeded and returned from the host's wait. IRQL: PASSIVE_LEVEL
   (the piece's thread); no lock held. */
static int HostLoad(void)
{
    static WCHAR cand[4][264];
    static const WCHAR *floppy[2] = { L"\\Device\\Floppy0\\WDMHOST.SYS", L"\\Device\\Floppy1\\WDMHOST.SYS" };
    OBJECT_ATTRIBUTES oa;
    UNICODE_STRING u;
    HANDLE k, own;
    WCHAR path[264];
    ULONG type = 0, got = 0, n = 0, i, one = 1, zero = 0;
    int r, take = -1, existing = 0;
    NTSTATUS st;

    if (!NT_SUCCESS(KeyPath(SERVICES, "WDMHOST", 7, TRUE, &k))) {
        Log("host: Services\\WDMHOST not made", 0, 0, NULL, 0);
        return 0;
    }
    r = ValueRead(k, L"ImagePath", &type, path, sizeof(path) - sizeof(WCHAR), &got);
    if (r > 0 && (type == REG_SZ || type == REG_EXPAND_SZ) && got >= 2 * sizeof(WCHAR)) {
        path[got / sizeof(WCHAR)] = 0;
        Copy(cand[n], path, (WLen(path) + 1) * sizeof(WCHAR));
        n++;
        existing = 1;
    }
    InitializeObjectAttributes(&oa, &OwnKey, OBJ_CASE_INSENSITIVE, NULL, NULL);
    if (NT_SUCCESS(ZwOpenKey(&own, KEY_READ, &oa))) {
        r = ValueRead(own, L"ImagePath", &type, path, sizeof(path) - sizeof(WCHAR), &got);
        if (r > 0 && (type == REG_SZ || type == REG_EXPAND_SZ)) {
            path[got / sizeof(WCHAR)] = 0;
            if (RdcubHostBeside(path, WLen(path), cand[n], 264)) n++;
        }
        ZwClose(own);
    }
    for (i = 0; i < 2; i++, n++) Copy(cand[n], floppy[i], (WLen(floppy[i]) + 1) * sizeof(WCHAR));
    for (i = 0; i < n && take < 0; i++) {
        if (HostFileGood(cand[i])) take = (int)i;
        else Log("host: not taken", 0, 0, cand[i], 264);
    }
    if (take < 0) {
        Log("host: no WDMHOST.SYS with rdc-winwdm's boot additions found; nothing hosted", 0, 0, NULL, 0);
        ZwClose(k);
        return 0;
    }
    Log("host: taken", 0, 0, cand[take], 264);
    if (!(take == 0 && existing)) {
        RtlInitUnicodeString(&u, L"ImagePath");
        (void)ZwSetValueKey(k, &u, 0, REG_EXPAND_SZ, cand[take], (WLen(cand[take]) + 1) * sizeof(WCHAR));
    }
    PutIfMissing(k, L"Type", REG_DWORD, &one, sizeof(one));
    PutIfMissing(k, L"Start", REG_DWORD, &zero, sizeof(zero));
    PutIfMissing(k, L"ErrorControl", REG_DWORD, &one, sizeof(one));
    PutIfMissing(k, L"Group", REG_SZ, L"SCSI miniport", sizeof(L"SCSI miniport"));
    ZwClose(k);
    RtlInitUnicodeString(&u, HOST_SERVICE);
    st = ZwLoadDriver(&u);
    Log("host: loaded, status", 1, (ULONG)st, NULL, 0);
    return NT_SUCCESS(st);
}

/* ------------------------------------------------------------------ */
/* The keyboard after a late start (record 0068, section 4)             */
/* ------------------------------------------------------------------ */

static PDEVICE_OBJECT LentClass;    /* the PS/2 keyboard's class device, referenced */
static PVOID LentService;           /* its class service callback */

/* \Driver\name, referenced (NT 4.0: NT 3.x has no ObReferenceObjectByName).
   As src/nt/ntinput.c's NtRefDriver. IRQL: PASSIVE_LEVEL; no lock held. */
static PDRIVER_OBJECT RefDriver(const WCHAR *Name)
{
    UNICODE_STRING u;
    PVOID obj = NULL;

    if (RefByName == NULL || DrvObjType == NULL || *DrvObjType == NULL) return NULL;
    RtlInitUnicodeString(&u, Name);
    if (!NT_SUCCESS(RefByName(&u, OBJ_CASE_INSENSITIVE, NULL, 0, *DrvObjType, KernelMode, NULL, &obj))) return NULL;
    return (PDRIVER_OBJECT)obj;
}

/* A checked floppy copy, read whole using the host candidate's size bound.
   IRQL: PASSIVE_LEVEL; no lock held. */
static int DiskFileGood(const WCHAR *Path)
{
    OBJECT_ATTRIBUTES oa;
    UNICODE_STRING u;
    IO_STATUS_BLOCK iosb;
    FILE_STANDARD_INFORMATION si;
    LARGE_INTEGER at;
    HANDLE h;
    PUCHAR b;
    ULONG size;
    NTSTATUS st;
    int good = 0;

    RtlInitUnicodeString(&u, Path);
    InitializeObjectAttributes(&oa, &u, OBJ_CASE_INSENSITIVE, NULL, NULL);
    st = ZwCreateFile(&h, GENERIC_READ | SYNCHRONIZE, &oa, &iosb, NULL, FILE_ATTRIBUTE_NORMAL,
                      FILE_SHARE_READ, FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE, NULL, 0);
    Log("disk: candidate open", 1, (ULONG)st, Path, WLen(Path));
    if (!NT_SUCCESS(st)) return 0;
    st = ZwQueryInformationFile(h, &iosb, &si, sizeof(si), FileStandardInformation);
    Log("disk: candidate size query", 1, (ULONG)st, NULL, 0);
    if (NT_SUCCESS(st) && si.EndOfFile.HighPart == 0 && si.EndOfFile.LowPart != 0 &&
        si.EndOfFile.LowPart <= HOST_FILE_MAX) {
        size = si.EndOfFile.LowPart;
        b = (PUCHAR)ExAllocatePool(PagedPool, size);
        if (b != NULL) {
            at.LowPart = 0;
            at.HighPart = 0;
            st = ZwReadFile(h, NULL, NULL, NULL, &iosb, b, size, &at, NULL);
            Log("disk: candidate read", 1, (ULONG)st, NULL, 0);
            if (NT_SUCCESS(st) && iosb.Information == size) good = RdcubDriverImage(b, size);
            ExFreePool(b);
        } else Log("disk: candidate allocation failed", 0, 0, NULL, 0);
    }
    ZwClose(h);
    Log("disk: candidate PE driver", 1, (ULONG)good, Path, WLen(Path));
    return good;
}

/* The temporary service's values are all explicit; a failure stops the load.
   IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS DiskPut(HANDLE K, const WCHAR *Name, ULONG Type, PVOID Data, ULONG Size)
{
    UNICODE_STRING u;
    NTSTATUS st;
    RtlInitUnicodeString(&u, Name);
    st = ZwSetValueKey(K, &u, 0, Type, Data, Size);
    Log("disk: RdcuDisk value written", 1, (ULONG)st, Name, WLen(Name));
    return st;
}

/* The original image can remain resident after its failed DriverEntry.
   A different image and disabled service serve Setup only (question 1933).
   IRQL: PASSIVE_LEVEL; no lock held. */
static void DiskLoad(void)
{
    UNICODE_STRING u;
    WCHAR path[264];
    HANDLE k;
    ULONG i, got = 0, type = 0, one = 1, four = 4, zero = 0;
    NTSTATUS st;
    int r;

    st = KeyPath(SERVICES, "Disk", 4, FALSE, &k);
    Log("disk: original service open", 1, (ULONG)st, NULL, 0);
    if (NT_SUCCESS(st)) {
        r = ValueRead(k, L"ImagePath", &type, path, sizeof(path) - sizeof(WCHAR), &got);
        path[got / sizeof(WCHAR)] = 0;
        Log("disk: original ImagePath read (1 read, 0 absent, -1 failed)", 1, (ULONG)r,
            r > 0 && (type == REG_SZ || type == REG_EXPAND_SZ) ? path : NULL, got / sizeof(WCHAR));
        ZwClose(k);
    }
    for (i = 0; RdcubDiskPath(i, path, 264); i++)
        if (DiskFileGood(path)) break;
    if (i == 2) {
        Log("disk: no checked RDCUDISK.SYS on either floppy", 0, 0, NULL, 0);
        return;
    }
    Log("disk: taken", 0, 0, path, WLen(path));
    st = KeyPath(SERVICES, "RdcuDisk", 8, TRUE, &k);
    Log("disk: RdcuDisk service open", 1, (ULONG)st, NULL, 0);
    if (!NT_SUCCESS(st)) return;
    /* Disable first so even a later write failure cannot leave a boot start. */
    st = DiskPut(k, L"Start", REG_DWORD, &four, sizeof(four));
    if (NT_SUCCESS(st)) st = DiskPut(k, L"Type", REG_DWORD, &one, sizeof(one));
    if (NT_SUCCESS(st)) st = DiskPut(k, L"ErrorControl", REG_DWORD, &zero, sizeof(zero));
    if (NT_SUCCESS(st)) st = DiskPut(k, L"Group", REG_SZ, L"SCSI Class", sizeof(L"SCSI Class"));
    if (NT_SUCCESS(st)) st = DiskPut(k, L"ImagePath", REG_SZ, path, (WLen(path) + 1) * sizeof(WCHAR));
    ZwClose(k);
    if (!NT_SUCCESS(st)) return;
    RtlInitUnicodeString(&u, SERVICES L"\\RdcuDisk");
    st = ZwLoadDriver(&u);
    Log("disk: RdcuDisk load status", 1, (ULONG)st, NULL, 0);
}

/* Counts are evidence only; the storage port owns ScsiPortCount.
   IRQL: PASSIVE_LEVEL; no lock held. */
static void DiskCounts(void)
{
    PCONFIGURATION_INFORMATION c = IoGetConfigurationInformation();
    Log("disk: DiskCount", 1, c->DiskCount, NULL, 0);
    Log("disk: ScsiPortCount", 1, c->ScsiPortCount, NULL, 0);
}

/* Repeat the stock class scan after the late port exists. The disk
   driver does this for IOCTL_DISK_FIND_NEW_DEVICES (NT 4.0 DDK
   src/storage/class/scsidisk/DISK.C, lines 2569 to 2582).
   IRQL: PASSIVE_LEVEL (the piece's thread); no lock held. */
static void DiskScan(int HostReady)
{
    PDRIVER_OBJECT disk;
    UNICODE_STRING key;
    NTSTATUS st;
    int refKnown = RefByName != NULL;
    int typeKnown = DrvObjType != NULL && *DrvObjType != NULL;

    if (StartKind != RDCUB_START_LATE) return;
    if (!HostReady || !refKnown || !typeKnown) {
        Log("disk: rescan skipped, host not done or name lookup unavailable", 0, 0, NULL, 0);
        return;
    }
    DiskCounts();
    disk = RefDriver(L"\\Driver\\Disk");
    if (RdcubDiskLoad(StartKind, HostReady, refKnown, typeKnown, disk != NULL)) {
        Log("disk: driver absent, loading once", 0, 0, NULL, 0);
        DiskLoad();
        DiskCounts();
        return;
    }
    if (RdcubDiskScan(StartKind, HostReady, refKnown, typeKnown, (ULONG_PTR)disk->DriverInit,
                       (ULONG_PTR)disk->DriverStart, disk->DriverSize)) {
        RtlInitUnicodeString(&key, SERVICES L"\\Disk");
        st = disk->DriverInit(disk, &key);
        Log("disk: rescan status", 1, (ULONG)st, NULL, 0);
    } else {
        Log("disk: rescan skipped, initialization outside its image", 0, 0, NULL, 0);
    }
    ObDereferenceObject(disk);
    DiskCounts();
}

/* Whether a driver object is the hosted keyboard's (\Driver\RDCUHDU).
   IRQL: <= DISPATCH_LEVEL; no lock held. */
static int HostedDriver(PDEVICE_OBJECT D)
{
    return RdcubHostedPort(RDCUB_FILE_DEVICE_8042_PORT, D->DriverObject->DriverName.Buffer,
                           D->DriverObject->DriverName.Length / sizeof(WCHAR), HOSTED_KBD);
}

/* WINUSB 1.4's KernelPtr, as src/nt/ntinput.c carries it.
   IRQL: <= DISPATCH_LEVEL; no lock held. */
static BOOLEAN KernelPtr(const void *P, ULONG Size)
{
    return (BOOLEAN)(P != NULL && (LONG_PTR)P < 0 && ((ULONG_PTR)P & (sizeof(PVOID) - 1)) == 0 &&
                     MmIsAddressValid((PVOID)P) && MmIsAddressValid((PUCHAR)P + Size - 1));
}

/* WINUSB 1.4's ImageOf, as src/nt/ntinput.c carries it: the loaded image
   that holds A, and its size. IRQL: <= DISPATCH_LEVEL; no lock held. */
static PUCHAR ImageOf(const void *A, ULONG *Size)
{
    PUCHAR p = (PUCHAR)((ULONG_PTR)A & ~(ULONG_PTR)0xFFF);
    int i;

    for (i = 0; i < 512 && (LONG_PTR)p < 0 && MmIsAddressValid(p); i++, p -= 0x1000) {
        ULONG e = *(ULONG *)(p + 0x3C);
        if (p[0] == 'M' && p[1] == 'Z' && e >= 0x40 && e < 0x1000 - 0x58 && *(ULONG *)(p + e) == 0x00004550) {
            *Size = *(ULONG *)(p + e + 0x50);
            return p;
        }
    }
    return NULL;
}

/* WINUSB 1.4's ClassConnect, as src/nt/ntinput.c carries it, with this
   piece in place of the port driver: Class, Service a CONNECT_DATA a
   keyboard class driver gave port device Port. IRQL: PASSIVE_LEVEL (the
   piece's thread); no lock held. */
static BOOLEAN ClassConnect(PDEVICE_OBJECT Port, PDEVICE_OBJECT Class, PVOID Service)
{
    PDRIVER_OBJECT drv;
    PUCHAR base, rd;
    ULONG size = 0;

    if (Class == Port || !KernelPtr(Class, sizeof(DEVICE_OBJECT)) || Class->Type != IO_TYPE_DEVICE ||
        Class->DeviceType != FILE_DEVICE_KEYBOARD)
        return FALSE;
    drv = Class->DriverObject;
    if (!KernelPtr(drv, sizeof(DRIVER_OBJECT)) || drv->Type != IO_TYPE_DRIVER || drv == Port->DriverObject ||
        drv == Me || (LONG_PTR)Service >= 0 || !MmIsAddressValid(Service))
        return FALSE;
    base = ImageOf(Service, &size);
    rd = (PUCHAR)drv->MajorFunction[IRP_MJ_READ];
    return (BOOLEAN)(base != NULL && rd >= base && rd < base + size && (PUCHAR)Service < base + size);
}

/* WINUSB 1.4's ScanPort, as src/nt/ntinput.c carries it: the connection
   in a port device's extension, both objects referenced for the life of
   the system (the piece has no unload); the hosted minidriver's ports are
   not scanned (section 4.2). IRQL: PASSIVE_LEVEL (the piece's thread); no
   lock held. */
static BOOLEAN ScanPort(PDEVICE_OBJECT D)
{
    PUCHAR ext, end;
    PVOID *p;

    if (D == NULL || D->DriverObject == Me || HostedDriver(D) || D->DeviceExtension == NULL ||
        D->Size <= sizeof(DEVICE_OBJECT))
        return FALSE;
    ext = (PUCHAR)D->DeviceExtension;
    end = (PUCHAR)D + D->Size;
    if (ext + (D->Size - sizeof(DEVICE_OBJECT)) < end) end = ext + (D->Size - sizeof(DEVICE_OBJECT));
    if (ext < (PUCHAR)D || end > ext + 0x2000) return FALSE;
    for (p = (PVOID *)ext; (PUCHAR)(p + 2) <= end; p++) {
        if (ClassConnect(D, (PDEVICE_OBJECT)p[0], p[1])) {
            if (!NT_SUCCESS(ObReferenceObjectByPointer(p[0], 0, NULL, KernelMode))) return FALSE;
            if (!NT_SUCCESS(ObReferenceObjectByPointer(D, 0, NULL, KernelMode))) {
                ObDereferenceObject(p[0]);
                return FALSE;
            }
            LentClass = (PDEVICE_OBJECT)p[0];
            LentService = p[1];
            /* where the connection lay, for the record of each build of
               the port driver (design record 0008, section 7) */
            Log("keyboard: the class connection found at extension offset", 1, (ULONG)((PUCHAR)p - ext), NULL, 0);
            return TRUE;
        }
    }
    return FALSE;
}

/* \Device\<Base><N> (N 0 to 7). IRQL: any; no lock held. */
static void PortName(WCHAR *Out, ULONG N)
{
    static const WCHAR base[] = L"\\Device\\KeyboardPort";
    ULONG i;
    for (i = 0; base[i]; i++) Out[i] = base[i];
    Out[i++] = (WCHAR)(L'0' + N);
    Out[i] = 0;
}

/* WINUSB 1.4's FindLent, as src/nt/ntinput.c carries it, kbdhid left out
   (no NT 3.1 to 4.0 driver of that name) and the hosted ports skipped:
   i8042prt's driver object by name where the kernel exports the lookup
   (NT 4.0), else the keyboard ports by name. IRQL: PASSIVE_LEVEL (the
   piece's thread); no lock held. */
static BOOLEAN FindLent(void)
{
    PDRIVER_OBJECT drv = RefDriver(L"\\Driver\\i8042prt");
    PDEVICE_OBJECT d, e;
    PFILE_OBJECT fo;
    UNICODE_STRING u;
    WCHAR name[32];
    BOOLEAN found = FALSE;
    ULONG i;

    if (drv != NULL) {
        for (d = drv->DeviceObject; d != NULL && !found; d = d->NextDevice) found = ScanPort(d);
        ObDereferenceObject(drv);
        if (found) return TRUE;
    }
    for (i = 0; i < 8 && !found; i++) {
        PortName(name, i);
        RtlInitUnicodeString(&u, name);
        if (!NT_SUCCESS(IoGetDeviceObjectPointer(&u, FILE_READ_ATTRIBUTES, &fo, &d))) continue;
        if (d->DriverObject != Me && !HostedDriver(d)) {
            for (e = d->DriverObject->DeviceObject; e != NULL && !found; e = e->NextDevice) found = ScanPort(e);
        }
        ObDereferenceObject(fo);
    }
    return found;
}

/* The hosted keyboard port (section 4.3): a \Device\KeyboardPortN of type
   FILE_DEVICE_8042_PORT whose driver object is \Driver\RDCUHDU; its file
   object kept, with its reference, for the life of the system.
   IRQL: PASSIVE_LEVEL (the piece's thread); no lock held. */
static PDEVICE_OBJECT HostedPort(void)
{
    PDEVICE_OBJECT d;
    PFILE_OBJECT fo;
    UNICODE_STRING u;
    WCHAR name[32];
    ULONG i;

    for (i = 0; i < 8; i++) {
        PortName(name, i);
        RtlInitUnicodeString(&u, name);
        if (!NT_SUCCESS(IoGetDeviceObjectPointer(&u, FILE_READ_ATTRIBUTES, &fo, &d))) continue;
        if (RdcubHostedPort(d->DeviceType, d->DriverObject->DriverName.Buffer,
                            d->DriverObject->DriverName.Length / sizeof(WCHAR), HOSTED_KBD)) {
            Log("keyboard: the hosted port", 0, 0, name, 32);
            return d;   /* fo kept: the reference stays */
        }
        ObDereferenceObject(fo);
    }
    return NULL;
}

/* The lending: once a second, at most LENT_TRIES times, the connection and
   the hosted port looked for; once both are there, the port is given the
   connection with its own connect and, where that succeeded, one enable.
   IRQL: PASSIVE_LEVEL (the piece's thread); no lock held. */
static void Lend(void)
{
    LARGE_INTEGER second;
    PDEVICE_OBJECT port = NULL;
    CONNECT_DATA cd;
    NTSTATUS st;
    ULONG tries;

    second.LowPart = (ULONG)-10000000L;
    second.HighPart = -1;
    for (tries = 0; tries < LENT_TRIES; tries++) {
        if (tries != 0) KeDelayExecutionThread(KernelMode, FALSE, &second);
        if (LentClass == NULL && !FindLent()) continue;
        if (port == NULL) port = HostedPort();
        if (port == NULL) continue;
        cd.ClassDeviceObject = LentClass;
        cd.ClassService = LentService;
        st = SendInternal(port, IOCTL_INTERNAL_KEYBOARD_CONNECT, &cd, sizeof(cd), NULL);
        if (st == STATUS_SHARING_VIOLATION) {
            Log("keyboard: the hosted port has a connection already; nothing more sent", 0, 0, NULL, 0);
            return;
        }
        if (!NT_SUCCESS(st)) {
            Log("keyboard: the connect failed", 1, (ULONG)st, NULL, 0);
            return;
        }
        st = SendInternal(port, IOCTL_INTERNAL_KEYBOARD_ENABLE, NULL, 0, NULL);
        Log("keyboard: the PS/2 keyboard's class connection lent to the hosted port; enable", 1, (ULONG)st, NULL, 0);
        return;
    }
    Log(LentClass == NULL ? "keyboard: no class connection found" : "keyboard: no hosted port found", 1, tries, NULL,
        0);
}

/* ------------------------------------------------------------------ */
/* The start                                                             */
/* ------------------------------------------------------------------ */

/* Open status of the system's driver directory. The handle never survives
   a probe. IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS DriverDirectory(void)
{
    OBJECT_ATTRIBUTES oa;
    UNICODE_STRING u;
    IO_STATUS_BLOCK iosb;
    HANDLE h;
    NTSTATUS st;

    RtlInitUnicodeString(&u, L"\\SystemRoot\\System32\\drivers");
    InitializeObjectAttributes(&oa, &u, OBJ_CASE_INSENSITIVE, NULL, NULL);
    st = ZwCreateFile(&h, FILE_LIST_DIRECTORY | SYNCHRONIZE, &oa, &iosb, NULL, 0,
                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, FILE_OPEN,
                      FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT, NULL, 0);
    if (NT_SUCCESS(st)) ZwClose(h);
    return st;
}

/* Declared here for the late poll; DriverEntry uses it too.
   IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS DeviceThere(const WCHAR *Name);

/* A single extra request after files and the host are available, bounded
   in requested delays even if either never appears. The start has already
   been released. IRQL: PASSIVE_LEVEL (system thread); no lock held. */
static void LateHost(void)
{
    LARGE_INTEGER half;
    ULONG ticks = 0;
    int action, files, host;

    if (RdcubLateAsk(StartKind, LateWaitS, 0, 0, 0) == 0) return;
    half.LowPart = (ULONG)-5000000L;
    half.HighPart = -1;
    Log("host: waiting for system files and host for the late request", 0, 0, NULL, 0);
    while (RdcubLateAsk(StartKind, LateWaitS, ticks, 0, 0) != 0) {
        files = NT_SUCCESS(DriverDirectory());
        host = files && NT_SUCCESS(DeviceThere(HOST_DEVICE));
        action = RdcubLateAsk(StartKind, LateWaitS, ticks, files, host);
        if (action == 1) {
            Log("host: system files available, late request", 0, 0, NULL, 0);
            HostAsk();
            return;
        }
        KeDelayExecutionThread(KernelMode, FALSE, &half);
        ticks++;
    }
    Log("host: late request wait expired", 0, 0, NULL, 0);
}

/* The piece's thread: the host step, which DriverEntry waits for, then
   the late boot request or the keyboard after a late start, then the log saved.
   IRQL: PASSIVE_LEVEL (a system thread); no lock held. */
static VOID Thread(PVOID Order)
{
    int order = (int)(ULONG_PTR)Order;
    int hostReady = 0;

    if (order == RDCUB_HOST_ASK) hostReady = HostAsk();
    else if (order == RDCUB_HOST_LOAD) hostReady = HostLoad();
    DiskScan(hostReady);
    KeSetEvent(&HostDone, IO_NO_INCREMENT, FALSE);
    LateHost();
    if (RdcubKeyboardLend(StartKind, KeyboardMap)) {
        if (LendWanted) Lend();
        else Log("keyboard: RdcUsbLendKeyboard is 0, not lent", 0, 0, NULL, 0);
    }
    LogFlush();
    PsTerminateSystemThread(STATUS_SUCCESS);
}

/* Whether a device of that name opens: its status.
   IRQL: PASSIVE_LEVEL (DriverEntry); no lock held. */
static NTSTATUS DeviceThere(const WCHAR *Name)
{
    UNICODE_STRING u;
    PFILE_OBJECT fo;
    PDEVICE_OBJECT d;
    NTSTATUS st;

    RtlInitUnicodeString(&u, Name);
    st = IoGetDeviceObjectPointer(&u, FILE_READ_ATTRIBUTES, &fo, &d);
    if (NT_SUCCESS(st)) ObDereferenceObject(fo);
    return st;
}

/* Text-mode Setup has its own hive. Its Setupdd service is available
   before OEM drivers start, even if no keyboard port connected.
   IRQL: PASSIVE_LEVEL (DriverEntry); no lock held. */
static NTSTATUS SetupService(void)
{
    HANDLE key;
    NTSTATUS st = KeyPath(SERVICES, "Setupdd", 7, FALSE, &key);
    if (NT_SUCCESS(st)) ZwClose(key);
    return st;
}

#define KEYBOARD_CLASS_MAP_VALUE L"\\Device\\KeyboardClass0"

/* Read kbdclass's mapping without opening the live class device: closing
   a trusted open on NT 3.5 stops Setup's keyboard reads.
   IRQL: PASSIVE_LEVEL (DriverEntry); no lock held. */
static NTSTATUS KeyboardClassMap(NTSTATUS *queryStatus)
{
    /* Room for the fixed fields and the entire value name, including
       its terminator. The DDK structure already includes Name[1]. */
    UCHAR buf[sizeof(KEY_VALUE_BASIC_INFORMATION) + sizeof(KEYBOARD_CLASS_MAP_VALUE)];
    UNICODE_STRING keyName, valueName;
    OBJECT_ATTRIBUTES oa;
    HANDLE key;
    ULONG len = 0;
    NTSTATUS openStatus;

    RtlInitUnicodeString(&keyName, L"\\Registry\\Machine\\HARDWARE\\DEVICEMAP\\KEYBOARDCLASS");
    InitializeObjectAttributes(&oa, &keyName, OBJ_CASE_INSENSITIVE, NULL, NULL);
    openStatus = ZwOpenKey(&key, KEY_QUERY_VALUE, &oa);
    if (openStatus == STATUS_SUCCESS) {
        RtlInitUnicodeString(&valueName, KEYBOARD_CLASS_MAP_VALUE);
        *queryStatus = ZwQueryValueKey(key, &valueName, KeyValueBasicInformation, buf, sizeof(buf), &len);
        ZwClose(key);
    }
    return openStatus;
}

/* The link keeps .rsrc non-discardable so the hosted images survive
   the I/O manager's post-DriverEntry cleanup.
   IRQL: PASSIVE_LEVEL; no lock held. */
NTSTATUS NTAPI DriverEntry(PDRIVER_OBJECT Drv, PUNICODE_STRING RegistryPath)
{
    UNICODE_STRING u;
    PDEVICE_OBJECT provider = NULL;
    const unsigned char *keys;
    unsigned long keysLen;
    UCHAR *kernel;
    HANDLE th;
    LARGE_INTEGER wait;
    NTSTATUS st, setupStatus, directoryStatus, mapOpenStatus;
    NTSTATUS mapQueryStatus = STATUS_SUCCESS;
    int order;
    ULONG i;

    Me = Drv;
    KeInitializeSpinLock(&LogLock);
    KeInitializeEvent(&HostDone, NotificationEvent, FALSE);
    for (i = 0; i * sizeof(WCHAR) < RegistryPath->Length && i < 255; i++) OwnKeyBuf[i] = RegistryPath->Buffer[i];
    OwnKeyBuf[i] = 0;
    RtlInitUnicodeString(&OwnKey, OwnKeyBuf);
    Log("started", 0, 0, NULL, 0);
    if (!OwnImage(Drv)) {
        Log("its own image not found; nothing done", 0, 0, NULL, 0);
        return STATUS_UNSUCCESSFUL;
    }
    kernel = ImportedImage(ImageBase, "ntoskrnl.exe");
    RefByName = (OB_REF_NAME)ImageExport(kernel, "ObReferenceObjectByName");
    DrvObjType = (POBJECT_TYPE *)ImageExport(kernel, "IoDriverObjectType");
    if (RdcubResFind(ImageBase, ImageSize, RDCUB_RT_RCDATA, KEYS_RES, &keys, &keysLen)) {
        Keys = (const char *)keys;
        KeysLen = keysLen;
    } else {
        Log("no key list in its image", 0, 0, NULL, 0);
    }
    Settings();

    /* The provider (W1). Another of the same name: logged, the start goes
       on, the host taking that one's images. */
    RtlInitUnicodeString(&u, RDCUB_PROVIDER_NAME);
    st = IoCreateDevice(Drv, 0, &u, FILE_DEVICE_UNKNOWN, 0, FALSE, &provider);
    if (NT_SUCCESS(st)) {
        Drv->MajorFunction[IRP_MJ_CREATE] = Dispatch;
        Drv->MajorFunction[IRP_MJ_CLOSE] = Dispatch;
        Drv->MajorFunction[IRP_MJ_INTERNAL_DEVICE_CONTROL] = Dispatch;
        provider->Flags &= ~DO_DEVICE_INITIALIZING;
    } else {
        Log("the provider device not made", 1, (ULONG)st, NULL, 0);
    }

    /* Section 4.1. The host and keys must be available in Setup even
       without a keyboard connection to lend. */
    setupStatus = SetupService();
    directoryStatus = DriverDirectory();
    mapOpenStatus = KeyboardClassMap(&mapQueryStatus);
    StartKind = RdcubStartKind((unsigned long)setupStatus, (unsigned long)directoryStatus,
                               (unsigned long)mapOpenStatus, (unsigned long)mapQueryStatus,
                               &KeyboardMap);
    Log("Setupdd service open status", 1, (ULONG)setupStatus, NULL, 0);
    Log("system driver directory open status", 1, (ULONG)directoryStatus, NULL, 0);
    Log("keyboard: KEYBOARDCLASS key open status", 1, (ULONG)mapOpenStatus, NULL, 0);
    if (mapOpenStatus == STATUS_SUCCESS)
        Log("keyboard: KeyboardClass0 value query status", 1, (ULONG)mapQueryStatus, NULL, 0);
    Log(StartKind == RDCUB_START_LATE ? "a late start" :
        StartKind == RDCUB_START_BOOT ? "a boot start" : "start unknown", 0, 0, NULL, 0);
    if (StartKind == RDCUB_START_BOOT) ClassPorts();
    if (Keys != NULL && RdcubKeysWanted(StartKind, DriversKey(), Pending(-1))) {
        /* At a boot start the writing is marked pending first, and the
           mark cleared only once every line is written, so that a start
           that stops part way or fails a write leaves the next boot start
           to finish it (question 1761). */
        if (StartKind == RDCUB_START_BOOT && !Pending(1)) {
            /* No mark, no writing: the Drivers key stays absent, so the
               next boot start tries again. */
            Log("key list: RdcUsbBootKeysPending not set; the list not written at this start", 0, 0, NULL, 0);
        } else if (KeysWrite() == 0 && StartKind == RDCUB_START_BOOT && !Pending(0)) {
            Log("key list: written whole, but RdcUsbBootKeysPending not cleared", 0, 0, NULL, 0);
        }
    }

    /* The host (section 3.3), in the piece's own thread, which this start
       waits for, bounded: a host loaded from here must not wait on the
       start it is loaded from. */
    order = RdcubOrder(NT_SUCCESS(DeviceThere(HOST_DEVICE)), StartKind);
    Log(order == RDCUB_HOST_ASK ? "host: there, asked" : order == RDCUB_HOST_LOAD ? "host: not there, to be loaded" :
        "host: not there yet, it starts later", 0, 0, NULL, 0);
    if (order == RDCUB_HOST_LATER && RdcubLateAsk(StartKind, LateWaitS, 0, 0, 0) == 0) {
        LogFlush();
        return STATUS_SUCCESS;
    }
    st = PsCreateSystemThread(&th, THREAD_ALL_ACCESS, NULL, NULL, NULL, Thread, (PVOID)(ULONG_PTR)order);
    if (!NT_SUCCESS(st)) {
        Log("its thread not made", 1, (ULONG)st, NULL, 0);
        LogFlush();
        return STATUS_SUCCESS;
    }
    ZwClose(th);
    wait.LowPart = (ULONG)(-(LONG)HOST_WAIT_S * 10000000L);
    wait.HighPart = -1;
    if (KeWaitForSingleObject(&HostDone, Executive, KernelMode, FALSE, &wait) == STATUS_TIMEOUT)
        Log("host: not done within the start's wait; the start goes on", 0, 0, NULL, 0);
    LogFlush();
    return STATUS_SUCCESS;
}
