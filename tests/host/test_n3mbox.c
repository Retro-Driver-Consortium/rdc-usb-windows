/* Compare the VxD allocation with the 32-bit mailbox ABI in record 0267.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "../../src/wdm/net/ndisn/rdcu_95_ndis.h"
#include "../../src/wdm/net/ndisn/rdcu_nc.h"
#include "../../src/wdm/net/ndisn/rdcu_nc_mbox.h"
#include "../../src/vxd/pfw/rdcu_pfw_mbox.h"
#include "../../src/vxd/pfw/rdcu_pfw.h"

#define SAME_OFFSET(field) (offsetof(PFW_MBOX, field) == offsetof(RDCU_MBOX, field))
#define ABI_ASSERT(name, test) typedef char name[(test) ? 1 : -1]

ABI_ASSERT(MagicValue, PFW_MBOX_MAGIC == RDCU_MBOX_MAGIC);
ABI_ASSERT(VersionValue, PFW_MBOX_VERSION == RDCU_MBOX_VERSION);
ABI_ASSERT(SlotCount, PFW_MBOX_SLOTS == RDCU_MBOX_SLOTS);
ABI_ASSERT(MagicOffset, SAME_OFFSET(Magic));
ABI_ASSERT(VersionOffset, SAME_OFFSET(Version));
ABI_ASSERT(SizeOffset, SAME_OFFSET(Size));
ABI_ASSERT(SlotsOffset, SAME_OFFSET(Slots));
/* The array and its first element have the same address. */
ABI_ASSERT(FirstSlotOffset, SAME_OFFSET(Slot));
ABI_ASSERT(MailboxSize, PFW_MBOX_BYTES == sizeof(RDCU_MBOX));
ABI_ASSERT(AllocationSize, sizeof(PFW_MBOX) == sizeof(RDCU_MBOX));

ABI_ASSERT(MailboxAtStart, offsetof(PFW_MAILBOX_STORAGE, Mailbox) == 0);
ABI_ASSERT(StubsAdjacent, offsetof(PFW_MAILBOX_STORAGE, Stubs) == sizeof(RDCU_MBOX));
ABI_ASSERT(StubSize, sizeof(PFW_STUBS) == 140);
ABI_ASSERT(StubStorageSize, sizeof(PFW_MAILBOX_STORAGE) == sizeof(RDCU_MBOX) + 140);
ABI_ASSERT(StubWords, offsetof(PFW_STUBS, Slot) % 4 == 0 &&
           offsetof(PFW_STUB_SLOT, Active) == 4 && sizeof(PFW_STUB_SLOT) == 28);

static unsigned checks = 15, failures;
static PFW_U32 vmmVersion;
static unsigned forwarded, interleaves, cut;
static unsigned char frame[32];
static PFW_STUB_SLOT *current;
static XHCI_CM_NET_STATS sample;

#define CHECK(test) do { \
    ++checks; \
    if (!(test)) { \
        ++failures; \
        printf("line %d: %s\n", __LINE__, #test); \
    } \
} while (0)

void PfwStubInterleave(PFW_STUB_SLOT *slot)
{
    CHECK(slot == current && slot->Active == 1 && slot->Attached);
    ++interleaves;
    if (cut)
        slot->Attached = 0;
}

static void RDCU95_API Link(void *ctx, unsigned char up)
{
    CHECK(ctx == &forwarded && up == 1 && current->Active == 1);
    ++forwarded;
}

static void RDCU95_API Receive(void *ctx, const void *bytes,
                               unsigned long len, unsigned long flags)
{
    CHECK(ctx == &forwarded && bytes == frame && len == sizeof(frame) &&
          flags == 7 && current->Active == 1);
    ++forwarded;
}

static void RDCU95_API Tx(void *ctx, unsigned long count)
{
    CHECK(ctx == &forwarded && count == 3 && current->Active == 1);
    ++forwarded;
}

static void RDCU95_API Stats(void *ctx, XHCI_CM_NET_STATS *stats)
{
    CHECK(ctx == &forwarded && stats == &sample && current->Active == 1);
    ++forwarded;
}

static void Invoke(const PFW_CALLBACKS *entry)
{
    entry->LinkChange(current, 1);
    CHECK(current->Active == 0);
    entry->Receive(current, frame, sizeof(frame), 7);
    CHECK(current->Active == 0);
    entry->TxDone(current, 3);
    CHECK(current->Active == 0);
    entry->Stats(current, &sample);
    CHECK(current->Active == 0);
}

/* Satisfy the real DDB's control pointer without running VMM services. */
void PfwControl(void)
{
}

int PfwCtrl(PFW_U32 msg);

PFW_U32 PfwGetVmmVersion(void)
{
    return vmmVersion;
}

/* The absent VxD key leaves the line-pass switch at its default and runs
 * every pass. */
static unsigned long decodeOnly;    /* RdcUsbPfwDecodeOnly, 0: no key */

PFW_U32 PfwRegOpenKey(PFW_U32 hkey, const char *sub, PFW_U32 *result)
{
    (void)hkey;
    (void)sub;
    (void)result;
    return decodeOnly != 0 ? 0 : PFW_RC_NOT_FOUND;
}

PFW_U32 PfwRegQueryValueEx(PFW_U32 hkey, const char *name, PFW_U32 *reserved,
                           PFW_U32 *type, void *data, PFW_U32 *bytes)
{
    (void)hkey;
    (void)reserved;
    if (strcmp(name, "RdcUsbPfwDecodeOnly") != 0) {
        return PFW_RC_NOT_FOUND;
    }
    CHECK(*bytes == 4);
    *type = PFW_TYPE_DWORD;
    *(PFW_U32 *)data = decodeOnly;
    return 0;
}

PFW_U32 PfwRegCloseKey(PFW_U32 hkey)
{
    (void)hkey;
    return 0;
}

PFW_U32 PfwRegCreateKey(PFW_U32 hkey, const char *sub, PFW_U32 *result)
{
    (void)hkey;
    (void)sub;
    (void)result;
    return PFW_RC_NOT_FOUND;
}

PFW_U32 PfwRegSetValueEx(PFW_U32 hkey, const char *name, PFW_U32 reserved,
                         PFW_U32 type, const void *data, PFW_U32 bytes)
{
    (void)hkey;
    (void)name;
    (void)reserved;
    (void)type;
    (void)data;
    (void)bytes;
    return PFW_RC_NOT_FOUND;
}

PFW_U32 PfwCfgRead(PFW_U32 bus, PFW_U32 devfn, PFW_U32 off)
{
    (void)bus;
    (void)devfn;
    (void)off;
    return 0xFFFFFFFFUL;
}

void PfwCfgWrite(PFW_U32 bus, PFW_U32 devfn, PFW_U32 off, PFW_U32 val)
{
    (void)bus;
    (void)devfn;
    (void)off;
    (void)val;
    CHECK(0); /* An empty PCI bus gives the scan nothing to write. */
}

void PfwCfgWrite8(PFW_U32 bus, PFW_U32 devfn, PFW_U32 off, PFW_U32 val)
{
    PfwCfgWrite(bus, devfn, off, val);
}

static void CheckCriticalInit(PFW_U32 version)
{
    PFW_MBOX *box = &PfwMailbox.Mailbox;
    unsigned prior = failures;

    /* Model the loader clearing the reference and require fresh headers
     * on each run so the previous case cannot mask a missing init. */
    RDCUPFW_DDB.ReferenceData = 0;
    box->Magic = 0;
    box->Version = 0;
    box->Size = 0;
    box->Slots = 0;

    vmmVersion = version;
    memset(&PfwRes, 0, sizeof(PfwRes));
    CHECK(PfwCtrl(PFW_SYS_CRITICAL_INIT) == 0);
    /* The scan's own bit and the switch's reading show which passes ran. */
    if (decodeOnly == 1) {
        CHECK(PfwRes.Result == PFW_RES_DECODE_ONLY && PfwRes.Switch.Setting == 0);
    } else {
        CHECK((PfwRes.Result & PFW_RES_DONE) != 0 &&
              (PfwRes.Result & PFW_RES_DECODE_ONLY) == 0 &&
              PfwRes.Switch.Setting ==
                  (PFW_U32)(decodeOnly ? PFW_SW_ON : PFW_SW_FAILED));
    }
    CHECK(RDCUPFW_DDB.ReferenceData == (unsigned long)&PfwMailbox);
    CHECK(box->Magic == RDCU_MBOX_MAGIC && box->Version == RDCU_MBOX_VERSION &&
          box->Size == sizeof(RDCU_MBOX) && box->Slots == RDCU_MBOX_SLOTS);
    if (failures != prior)
        printf("Sys_Critical_Init with VMM %04lX failed\n", version);
}

int main(void)
{
    unsigned i;
    PFW_MBOX *box = &PfwMailbox.Mailbox;
    PFW_STUBS *stubs = &PfwMailbox.Stubs;
    unsigned long reference = RDCUPFW_DDB.ReferenceData;

    CHECK(offsetof(PFW_DDB, ReferenceData) == 0x2C &&
          reference == (unsigned long)&PfwMailbox && reference == (unsigned long)box &&
          (unsigned long)box % 4 == 0 && (unsigned long)stubs % 4 == 0 &&
          (unsigned long)stubs - reference == sizeof(RDCU_MBOX) &&
          offsetof(PFW_MBOX, Slot) % 4 == 0 && sizeof(RDCU_MBOX_SLOT) % 4 == 0);
    RDCUPFW_DDB.ReferenceData = 0;
    PfwMboxPublish(&RDCUPFW_DDB, &PfwMailbox);
    CHECK(RDCUPFW_DDB.ReferenceData == (unsigned long)&PfwMailbox);
    CHECK(box->Magic == RDCU_MBOX_MAGIC && box->Version == RDCU_MBOX_VERSION &&
          box->Size == sizeof(RDCU_MBOX) && box->Slots == RDCU_MBOX_SLOTS);
    for (i = 0; i < sizeof(box->Slot); ++i)
        CHECK(box->Slot[i] == 0);
    CHECK(stubs->Magic == PFW_STUB_MAGIC && stubs->Version == PFW_STUB_VERSION &&
          stubs->Size == sizeof(*stubs));

    for (decodeOnly = 0; decodeOnly < 3; ++decodeOnly) {
        CheckCriticalInit(0x0400UL);
        CheckCriticalInit(0x040AUL);
    }

    for (i = 0; i < PFW_STUB_SLOTS; ++i) {
        unsigned prior = forwarded;

        current = &stubs->Slot[i];
        CHECK(!current->Attached && !current->Active && !current->RealContext);
        current->Real.LinkChange = Link;
        current->Real.Receive = Receive;
        current->Real.TxDone = Tx;
        current->Real.Stats = Stats;
        current->RealContext = &forwarded;
        Invoke(&stubs->Entry);
        CHECK(forwarded == prior && interleaves == i * 5);
        current->Attached = 1;
        Invoke(&stubs->Entry);
        CHECK(forwarded == prior + 4 && interleaves == i * 5 + 4);
        cut = 1;
        stubs->Entry.Receive(current, frame, sizeof(frame), 7);
        cut = 0;
        CHECK(!current->Attached && !current->Active &&
              forwarded == prior + 4 && interleaves == i * 5 + 5);
        Invoke(&stubs->Entry);
        CHECK(forwarded == prior + 4 && interleaves == i * 5 + 5);
    }
    current = &stubs->Slot[0];
    current->Real.LinkChange = 0;
    current->Real.Receive = 0;
    current->Real.TxDone = 0;
    current->Real.Stats = 0;
    current->Attached = 1;
    i = interleaves;
    Invoke(&stubs->Entry);
    CHECK(current->Attached && interleaves == i + 4 && forwarded == PFW_STUB_SLOTS * 4);
    printf("%u checks, %u failures\n", checks, failures);
    return failures != 0;
}
