/*
 * lsrx.c - a test-only receiver of the connection manager's link-state
 * channel (src/wdm/cm/rdcu_linkstate.h, interface 2; design record 0028,
 * section 9; tests/guests/linkstate/README.md). A legacy kernel driver for
 * Windows 2000 and XP, x86. Test scaffolding: no part of any driver this
 * repository ships.
 *
 * In a system thread of its own it opens \Callback\Stor98LinkState without
 * creating it, once a second until it is there, asks it for the table
 * (ExNotifyCallback with STOR98LS_QUERY) and from then on reads every entry
 * every 100 ms by the header's sequence-lock rule. It writes a line to
 * port 0xE9, QEMU's isa-debugcon, at its start, when the object is or is
 * not found, for the table's header, and for each entry whose bus, slot,
 * generation or flags changed. It binds to an entry's generation when it
 * first reads the entry UP, and again at a newer generation read UP after
 * the entry was read not UP (a new instance, as a receiver's HwFindAdapter
 * after a removal would bind); it acknowledges DOWN_QUIESCED by writing
 * AckGeneration only when LinkGeneration is the bound one, as the header's
 * entry protocol, step 3, has it. It never unloads.
 *
 * Every routine here runs at PASSIVE_LEVEL, and none holds a lock.
 */

#include <ntddk.h>
#include "rdcu_linkstate.h"

NTKERNELAPI VOID ExNotifyCallback(PVOID CallbackObject, PVOID Argument1,
                                  PVOID Argument2);

#define LS_POLL_MS 100
#define LS_OPEN_EVERY 10    /* polls between two opens of the object */

typedef struct _LS_SEEN {
    ULONG Valid;
    ULONG Bus;
    ULONG Slot;
    ULONG Gen;
    ULONG Flags;
    ULONG Ack;
    ULONG Bound;            /* the bound generation, 0 none */
    ULONG WasUp;
} LS_SEEN;

static LS_SEEN lsSeen[STOR98LS_ENTRIES];
static ULONG lsTick;
/* Whether the last look opened the object: "no-object" when it did not,
 * "no-table" when it did and its callback gave no table. */
static ULONG lsOpened;

/* One line to port 0xE9, '\n' ended. */
static VOID lsPut(const char *s)
{
    while (*s != 0) {
        WRITE_PORT_UCHAR((PUCHAR)0xE9, (UCHAR)*s);
        s++;
    }
}

static VOID lsHex(ULONG v)
{
    static const char digits[] = "0123456789ABCDEF";
    char b[9];
    int i;

    for (i = 7; i >= 0; i--) {
        b[i] = digits[v & 0xF];
        v >>= 4;
    }
    b[8] = 0;
    lsPut(b);
}

/* "LSRX <tick> <what>" and up to four values in hex. */
static VOID lsLine(const char *what, ULONG n, ULONG a, ULONG b, ULONG c,
                   ULONG d)
{
    lsPut("LSRX ");
    lsHex(lsTick);
    lsPut(" ");
    lsPut(what);
    if (n > 0) { lsPut(" "); lsHex(a); }
    if (n > 1) { lsPut(" "); lsHex(b); }
    if (n > 2) { lsPut(" "); lsHex(c); }
    if (n > 3) { lsPut(" "); lsHex(d); }
    lsPut("\n");
}

static VOID lsSleep(ULONG ms)
{
    LARGE_INTEGER due;

    due.QuadPart = -(LONGLONG)ms * 10000;
    KeDelayExecutionThread(KernelMode, FALSE, &due);
}

/* The table, or NULL: the object opened, never created, and asked once. */
static PSTOR98LS_TABLE lsFind(VOID)
{
    static WCHAR name[] = STOR98LS_CALLBACK_NAME;
    UNICODE_STRING text;
    OBJECT_ATTRIBUTES attributes;
    PCALLBACK_OBJECT object;
    PSTOR98LS_TABLE table;
    NTSTATUS status;

    RtlInitUnicodeString(&text, name);
    InitializeObjectAttributes(&attributes, &text, OBJ_CASE_INSENSITIVE,
                               NULL, NULL);
    object = NULL;
    lsOpened = 0;
    status = ExCreateCallback(&object, &attributes, FALSE, TRUE);
    if (!NT_SUCCESS(status) || object == NULL) {
        return NULL;
    }
    lsOpened = 1;
    table = NULL;
    ExNotifyCallback(object, STOR98LS_QUERY, &table);
    ObDereferenceObject(object);
    return table;
}

/* The header's read: TRUE with a consistent copy of entry `i`. */
static BOOLEAN lsRead(PSTOR98LS_TABLE t, ULONG i, STOR98LS_ENTRY *copy)
{
    ULONG s;

    s = t->Entry[i].Sequence;
    if ((s & 1) != 0) {
        return FALSE;
    }
    copy->BusNumber = t->Entry[i].BusNumber;
    copy->SlotNumber = t->Entry[i].SlotNumber;
    copy->LinkGeneration = t->Entry[i].LinkGeneration;
    copy->Flags = t->Entry[i].Flags;
    copy->AckGeneration = t->Entry[i].AckGeneration;
    return (BOOLEAN)(t->Entry[i].Sequence == s);
}

static VOID lsEntry(PSTOR98LS_TABLE t, ULONG i)
{
    STOR98LS_ENTRY e;
    LS_SEEN *w;
    BOOLEAN up;

    if (!lsRead(t, i, &e)) {
        return;
    }
    w = &lsSeen[i];
    up = (BOOLEAN)((e.Flags & (STOR98LS_IN_USE | STOR98LS_UP)) ==
                   (STOR98LS_IN_USE | STOR98LS_UP));
    if (up && (w->Bound == 0 || (!w->WasUp && e.LinkGeneration > w->Bound))) {
        w->Bound = e.LinkGeneration;
        lsLine("bind", 2, i, e.LinkGeneration, 0, 0);
    }
    w->WasUp = up ? 1 : 0;
    if (!w->Valid || w->Bus != e.BusNumber || w->Slot != e.SlotNumber ||
        w->Gen != e.LinkGeneration || w->Flags != e.Flags ||
        w->Ack != e.AckGeneration) {
        lsPut("LSRX ");
        lsHex(lsTick);
        lsPut(" entry ");
        lsHex(i);
        lsPut(" bus ");
        lsHex(e.BusNumber);
        lsPut(" slot ");
        lsHex(e.SlotNumber);
        lsPut(" gen ");
        lsHex(e.LinkGeneration);
        lsPut(" flags ");
        lsHex(e.Flags);
        lsPut(" ack ");
        lsHex(e.AckGeneration);
        lsPut("\n");
        w->Valid = 1;
        w->Bus = e.BusNumber;
        w->Slot = e.SlotNumber;
        w->Gen = e.LinkGeneration;
        w->Flags = e.Flags;
        w->Ack = e.AckGeneration;
    }
    if ((e.Flags & STOR98LS_DOWN_QUIESCED) != 0 && w->Bound != 0 &&
        e.LinkGeneration >= w->Bound) {
        if (e.LinkGeneration == w->Bound &&
            e.AckGeneration != e.LinkGeneration) {
            /* R6d: one aligned 32-bit store by an interlocked exchange. */
            (VOID)InterlockedExchange((PLONG)&t->Entry[i].AckGeneration,
                                      (LONG)e.LinkGeneration);
            lsLine("ack", 2, i, e.LinkGeneration, 0, 0);
        }
    }
}

static VOID lsThread(PVOID context)
{
    PSTOR98LS_TABLE table;
    ULONG wait;
    ULONG absentSaid;
    ULONG i;

    UNREFERENCED_PARAMETER(context);
    table = NULL;
    wait = 0;
    absentSaid = 0;
    lsLine("start", 0, 0, 0, 0, 0);
    for (;;) {
        if (table == NULL) {
            if (wait == 0) {
                table = lsFind();
                if (table == NULL) {
                    /* Said once, then every minute. */
                    if (absentSaid == 0 || lsTick - absentSaid >= 600) {
                        lsLine(lsOpened ? "no-table" : "no-object", 0, 0, 0,
                               0, 0);
                        absentSaid = lsTick == 0 ? 1 : lsTick;
                    }
                } else {
                    lsLine("table", 4, table->Signature, table->Version,
                           table->Count, table->Cookie);
                }
                wait = LS_OPEN_EVERY;
            }
            wait--;
        }
        if (table != NULL && table->Signature == STOR98LS_SIGNATURE &&
            table->Version == STOR98LS_VERSION &&
            table->Count == STOR98LS_ENTRIES) {
            for (i = 0; i < STOR98LS_ENTRIES; i++) {
                lsEntry(table, i);
            }
        }
        lsSleep(LS_POLL_MS);
        lsTick++;
    }
}

NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath)
{
    HANDLE thread;
    NTSTATUS status;

    UNREFERENCED_PARAMETER(RegistryPath);
    DriverObject->DriverUnload = NULL;
    status = PsCreateSystemThread(&thread, THREAD_ALL_ACCESS, NULL, NULL,
                                  NULL, lsThread, NULL);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    ZwClose(thread);
    return STATUS_SUCCESS;
}
