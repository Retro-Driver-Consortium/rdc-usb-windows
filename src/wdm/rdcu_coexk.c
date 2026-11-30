/*
 * rdcu_coexk.c - the kernel half of the start's check beside WINUSB's NT
 * driver (rdcu_coexk.h; design record 0061, section 7 and step 5): the
 * system's version from the registry and the opens by name. Each call is
 * one every host provides (docs/gap-analysis/winwdm-names.csv): on NT 3.1,
 * 3.5, 3.51 and 4.0 under WDMHOST.SYS, IoGetDeviceObjectPointer,
 * RtlInitUnicodeString and RtlQueryRegistryValues are the kernel's own, and
 * ObfDereferenceObject (ObDereferenceObject on x86) is the kernel's on 3.5
 * to 4.0 and WDMHOST.SYS's on 3.1; on Windows 95 WINWDM.386 provides all
 * four. Both drivers import them already. The decision is rdcu_coex.c's.
 *
 * Every function here runs at PASSIVE_LEVEL with no lock held.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <ntddk.h>
#include "rdcu_coexk.h"

/* CurrentVersion's text, as much of it as a version needs. */
#define RDCU_COEXK_TEXT_CHARS 16

typedef struct _RDCU_COEXK_TEXT {
    USHORT Text[RDCU_COEXK_TEXT_CHARS];
    ULONG Bytes;
    BOOLEAN Taken;
} RDCU_COEXK_TEXT;

/* The query routine: the value taken only when it is a REG_SZ, its first
 * bytes copied (RTL_QUERY_REGISTRY_DIRECT would need a UNICODE_STRING
 * buffer sized for a value of any length). IRQL: PASSIVE_LEVEL; no lock
 * held. */
static NTSTATUS NTAPI rdcuCoexTakeText(PWSTR ValueName, ULONG ValueType,
                                       PVOID ValueData, ULONG ValueLength,
                                       PVOID Context, PVOID EntryContext)
{
    RDCU_COEXK_TEXT *t = (RDCU_COEXK_TEXT *)EntryContext;
    const UCHAR *from = (const UCHAR *)ValueData;
    UCHAR *to = (UCHAR *)t->Text;
    ULONG n;
    ULONG i;

    UNREFERENCED_PARAMETER(ValueName);
    UNREFERENCED_PARAMETER(Context);
    if (ValueType != REG_SZ || ValueData == NULL) {
        return STATUS_SUCCESS;
    }
    n = (ValueLength < sizeof(t->Text)) ? ValueLength : sizeof(t->Text);
    n &= ~1UL;
    for (i = 0; i < n; i++) {
        to[i] = from[i];
    }
    t->Bytes = n;
    t->Taken = TRUE;
    return STATUS_SUCCESS;
}

/* The system's major version, 1 when read. IRQL: PASSIVE_LEVEL; no lock
 * held. */
static unsigned int rdcuCoexReadMajor(unsigned long *major)
{
    RTL_QUERY_REGISTRY_TABLE table[2];
    RDCU_COEXK_TEXT t;
    PUCHAR p;
    ULONG i;

    *major = 0;
    p = (PUCHAR)table;
    for (i = 0; i < sizeof(table); i++) {
        p[i] = 0;
    }
    t.Bytes = 0;
    t.Taken = FALSE;
    table[0].QueryRoutine = rdcuCoexTakeText;
    table[0].Flags = RTL_QUERY_REGISTRY_REQUIRED | RTL_QUERY_REGISTRY_NOEXPAND;
    table[0].Name = L"CurrentVersion";
    table[0].EntryContext = &t;
    /* The absolute path, which every NT release takes; the relative
     * RTL_REGISTRY_WINDOWS_NT names the same key. */
    (VOID)RtlQueryRegistryValues(
        RTL_REGISTRY_ABSOLUTE,
        L"\\Registry\\Machine\\Software\\Microsoft\\Windows NT\\CurrentVersion",
        table, NULL, NULL);
    if (!t.Taken) {
        return 0;
    }
    return RdcuCoexMajor(t.Text, t.Bytes, major);
}

/* IRQL: PASSIVE_LEVEL, as rdcuCoexReadMajor; no lock held. */
unsigned int RdcuCoexNtMajor(unsigned long *major)
{
    return rdcuCoexReadMajor(major);
}

/* One open by name: the status, the file object let go at once (its close
 * is sent to the driver that owns the name). IRQL: PASSIVE_LEVEL; no lock
 * held. */
static NTSTATUS rdcuCoexOpenName(PCWSTR name)
{
    UNICODE_STRING s;
    PFILE_OBJECT file;
    PDEVICE_OBJECT device;
    NTSTATUS status;

    RtlInitUnicodeString(&s, name);
    file = NULL;
    device = NULL;
    status = IoGetDeviceObjectPointer(&s, FILE_READ_ATTRIBUTES, &file,
                                      &device);
    if (NT_SUCCESS(status) && file != NULL) {
        ObDereferenceObject(file);
    }
    return status;
}

/* IRQL: PASSIVE_LEVEL; no lock held. */
ULONG RdcuCoexLook(ULONG nt, NTSTATUS *status)
{
    unsigned long major;
    unsigned int have;
    unsigned int ask;
    NTSTATUS newer;
    NTSTATUS older;
    ULONG verdict;

    *status = STATUS_SUCCESS;
    have = 0;
    major = 0;
    if (nt) {
        have = rdcuCoexReadMajor(&major);
    }
    ask = RdcuCoexAsk(nt ? 1U : 0U, have, major);
    if (!ask) {
        return (ULONG)RdcuCoexVerdict(0, 0, 0);
    }
    newer = rdcuCoexOpenName(L"\\Device\\WinUsbDev");
    older = (NTSTATUS)RDCU_COEX_STATUS_NAME_NOT_FOUND;
    if (RdcuCoexOpen((unsigned long)newer) == RDCU_COEX_OPEN_ABSENT) {
        older = rdcuCoexOpenName(L"\\Device\\UsbNtDev");
    }
    verdict = (ULONG)RdcuCoexVerdict(ask, (unsigned long)newer,
                                     (unsigned long)older);
    if (!RdcuCoexTakes(verdict)) {
        *status = (RDCU_COEX_NAME(verdict) == RDCU_COEX_NAME_WINUSBDEV)
                      ? newer : older;
    }
    return verdict;
}
