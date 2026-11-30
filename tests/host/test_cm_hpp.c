/*
 * test_cm_hpp.c - host decisions of design record 0066, sections 5 and 8.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include "../include/cm/rdcu_cm_hpp.h"
#include "rdcuhost.h"
#include "../include/cm/rdcu_cm_whpub.h"
#include "test_harness.h"

/* The Windows 2000 DDK's ntstatus.h supplies these 32-bit values. */
typedef RDCU_I32 NTSTATUS;
typedef RDCU_U32 ULONG;
typedef unsigned char UCHAR;
typedef void *PVOID;

#define STATUS_NOT_FOUND            ((NTSTATUS)0xC0000225UL)
#define STATUS_INVALID_DEVICE_STATE ((NTSTATUS)0xC0000184UL)
#define STATUS_INVALID_PARAMETER    ((NTSTATUS)0xC000000DUL)
#define STATUS_NOT_SUPPORTED        ((NTSTATUS)0xC00000BBUL)
#define NT_SUCCESS(status)          ((status) >= 0)
#define PCIConfiguration            4
#define CmZero(data, length)        memset(data, 0, length)
#define RtlCopyMemory               memcpy

struct RdcuHost {
    const int *Nhi;
};

typedef struct {
    NTSTATUS Status;
    ULONG Moved;
    ULONG Grant;
} HP_TEST_PDO;

typedef struct {
    struct RdcuHost Host;
    ULONG FinalWork;
    ULONG Count;
    struct {
        HP_TEST_PDO *Pdo;
        ULONG Grant;
    } Route[2];
} CM_HP, *PCM_HP;

static ULONG pdoCalls;
static ULONG halCalls;
static ULONG expectedOperation;
static const UCHAR configData[4] = { 0x12, 0x34, 0x56, 0x78 };

/* IRQL: host only; no lock. */
static int CmNhiHwAccess(const int *nhi)
{
    return *nhi;
}

/* IRQL: host only; no lock. */
static ULONG HalGetBusData(int type, ULONG bus, ULONG slot, UCHAR *out, ULONG length)
{
    halCalls++;
    CHECK_EQ(type, PCIConfiguration, "HAL eligibility configuration type");
    CHECK_EQ(bus, 6, "HAL eligibility bus");
    CHECK_EQ(slot, 3 | (2 << 5), "HAL eligibility slot");
    CHECK_EQ(length, 0x1c, "HAL eligibility reads through requested slice");
    memset(out, 0, length);
    memcpy(out + 0x18, configData, sizeof(configData));
    return length;
}

/* IRQL: host only; no lock. */
static NTSTATUS cmHpPdoRequest(HP_TEST_PDO *pdo, ULONG ioctl, PVOID request, ULONG length)
{
    RDCU_WH_PCI_TUNNEL *r = (RDCU_WH_PCI_TUNNEL *)request;

    pdoCalls++;
    CHECK_EQ(ioctl, RDCU_WH_IOCTL_TUNNEL, "private tunnel request");
    CHECK_EQ(length, sizeof(*r), "request buffer length");
    CHECK_EQ(r->Size, sizeof(*r), "request size");
    CHECK_EQ(r->Version, RDCU_WH_TUNNEL_VERSION, "request version");
    CHECK_EQ(r->Grant, pdo->Grant, "grant belongs to the requested PDO");
    CHECK_EQ(r->Operation, expectedOperation, "request operation");
    CHECK_EQ(r->Bus, 6, "request bus");
    CHECK_EQ(r->Device, 3, "request device");
    CHECK_EQ(r->Function, 2, "request function");
    CHECK_EQ(r->Offset, 0x18, "request offset");
    CHECK_EQ(r->Length, sizeof(configData), "request width");
    CHECK_EQ(r->Moved, 0, "request starts with no moved bytes");
    if (expectedOperation == RDCU_WH_TUNNEL_WRITE) {
        CHECK(memcmp(r->Data, configData, sizeof(configData)) == 0,
              "request carries the write bytes");
    } else {
        memcpy(r->Data, configData, sizeof(configData));
    }
    r->Moved = pdo->Moved;
    return pdo->Status;
}

#include "../include/cm/rdcu_cm_hpsvc.h"

/* IRQL: host only; no lock. */
static void test_tunnel_services(void)
{
    static const struct {
        NTSTATUS Status;
        ULONG Moved;
        ULONG Calls;
        RDCU_STATUS Result;
    } cases[] = {
        { 0,                           4, 1, RDCU_OK },
        { STATUS_NOT_FOUND,            0, 2, RDCU_OK },
        { STATUS_INVALID_DEVICE_STATE, 0, 2, RDCU_OK },
        { STATUS_NOT_FOUND,            1, 1, RDCU_E_IO },
        { STATUS_INVALID_DEVICE_STATE, 1, 1, RDCU_E_IO },
        { STATUS_INVALID_PARAMETER,    0, 1, RDCU_E_IO },
        { STATUS_NOT_SUPPORTED,        0, 1, RDCU_E_IO },
        { 0,                           2, 1, RDCU_E_IO },
        { 0,                           0, 1, RDCU_E_IO },
    };
    CM_HP h;
    HP_TEST_PDO pdo[2];
    UCHAR out[6];
    RDCU_U32 moved;
    RDCU_STATUS result;
    unsigned int i;
    int accessible = 1;

    memset(&h, 0, sizeof(h));
    CHECK_EQ(RdcuSvcWaitCancelled(NULL), RDCU_CANCEL_GONE, "no host");
    CHECK_EQ(RdcuSvcWaitCancelled(&h.Host), RDCU_CANCEL_GONE, "no NHI");
    h.Host.Nhi = &accessible;
    CHECK_EQ(RdcuSvcWaitCancelled(&h.Host), RDCU_CANCEL_NONE, "open NHI gate");
    accessible = 0;
    CHECK_EQ(RdcuSvcWaitCancelled(&h.Host), RDCU_CANCEL_STOPPING, "closed gate without a grant");
    h.FinalWork = 1;
    CHECK_EQ(RdcuSvcWaitCancelled(&h.Host), RDCU_CANCEL_GONE, "final work while stopping");
    accessible = 1;
    CHECK_EQ(RdcuSvcWaitCancelled(&h.Host), RDCU_CANCEL_GONE, "final work after claim change");
    h.FinalWork = 0;

    moved = 99;
    CHECK_EQ(RdcuSvcPciWriteAt(NULL, 6, 3, 2, 0x18, NULL, 0, &moved),
             RDCU_E_NOT_SUPPLIED, "write probe without a handle");
    CHECK_EQ(moved, 0, "no bytes moved by absent probe");
    CHECK_EQ(RdcuSvcPciWriteAt(&h.Host, 6, 3, 2, 0x18, NULL, 0, &moved),
             RDCU_E_NOT_SUPPLIED, "write probe without routes");
    CHECK_EQ(RdcuSvcPciWriteAt(NULL, 6, 3, 2, 0x18, configData, 4, &moved),
             RDCU_E_NOT_SUPPLIED, "write without a handle");

    h.Count = 2;
    pdo[0].Grant = h.Route[0].Grant = 11;
    pdo[1].Grant = h.Route[1].Grant = 22;
    h.Route[0].Pdo = &pdo[0];
    h.Route[1].Pdo = &pdo[1];
    pdo[1].Status = 0;
    pdo[1].Moved = 4;
    accessible = 0;
    CHECK_EQ(RdcuSvcWaitCancelled(&h.Host), RDCU_CANCEL_STOPPING, "closed gate with grants");
    moved = 99;
    CHECK_EQ(RdcuSvcPciWriteAt(&h.Host, 6, 3, 2, 0x18, NULL, 0, &moved),
             RDCU_OK, "write probe with routes");
    CHECK_EQ(moved, 0, "no bytes moved by successful probe");
    CHECK_EQ(pdoCalls, 0, "probes and unsupported writes send no requests");

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        pdo[0].Status = cases[i].Status;
        pdo[0].Moved = cases[i].Moved;
        memset(out, 0xff, sizeof(out));
        pdoCalls = 0;
        moved = 99;
        expectedOperation = RDCU_WH_TUNNEL_READ;
        result = RdcuSvcPciReadAt(&h.Host, 6, 3, 2, 0x18, out + 1, 4, &moved);
        CHECK_EQ(result, cases[i].Result, "tunnel read result");
        CHECK_EQ(pdoCalls, cases[i].Calls, "tunnel read route count");
        CHECK_EQ(moved, cases[i].Result == RDCU_OK ? 4 : 0, "tunnel read byte count");
        if (cases[i].Result == RDCU_OK) {
            CHECK(memcmp(out + 1, configData, sizeof(configData)) == 0, "read copies reply");
        } else {
            CHECK(memcmp(out + 1, "\0\0\0\0", 4) == 0, "failed read clears destination");
        }
        CHECK_EQ(out[0], 0xff, "read leading guard");
        CHECK_EQ(out[5], 0xff, "read trailing guard");

        pdoCalls = 0;
        moved = 99;
        expectedOperation = RDCU_WH_TUNNEL_WRITE;
        result = RdcuSvcPciWriteAt(&h.Host, 6, 3, 2, 0x18, configData, 4, &moved);
        CHECK_EQ(result, cases[i].Result, "tunnel write result");
        CHECK_EQ(pdoCalls, cases[i].Calls, "tunnel write route count");
        CHECK_EQ(moved, cases[i].Result == RDCU_OK ? 4 : 0, "tunnel write byte count");
    }
    CHECK_EQ(halCalls, 0, "core requests never fall back to HAL");
    pdoCalls = 0;
    CHECK_EQ(RdcuSvcPciReadAt(NULL, 6, 3, 2, 0x18, out, 4, &moved),
             RDCU_OK, "eligibility read");
    CHECK_EQ(halCalls, 1, "eligibility read uses HAL");
    CHECK_EQ(pdoCalls, 0, "eligibility read sends no PDO request");
    CHECK_EQ(moved, 4, "eligibility byte count");
    CHECK(memcmp(out, configData, sizeof(configData)) == 0, "eligibility slice");
}

/* IRQL: host only; no lock. */
static CM_HP_PORT_READ good(void)
{
    CM_HP_PORT_READ r;

    r.Exclusive = 1;
    r.Published = 1;
    r.CapFound = 1;
    r.PcieFlags = 0x140;
    r.SlotCap = 0x40;
    r.MemWin = 0x90008000UL;
    return r;
}

/* IRQL: host only; no lock. */
static void test_fact(void)
{
    unsigned long m;

    for (m = 0; m < 11; m++) {
        CHECK_EQ(CmHpOldNt(1, 1, m), m == 3 || m == 4, "major fact");
        CHECK_EQ(CmHpOldNt(1, 0, m), 0, "version not read");
        CHECK_EQ(CmHpOldNt(0, 1, m), 0, "VMM");
    }
    CHECK_EQ(CmHpOldNt(2, 1, 4), 0, "NT must be exactly 1");
    CHECK_EQ(CmHpOldNt(1, 2, 4), 0, "have must be exactly 1");
    CHECK_EQ(CmHpOldNt(1, 1, ULONG_MAX), 0, "large major");
}

/* Set one fault so pairwise checks prove the entire priority order.
 * IRQL: host only; no lock. */
static void fault(CM_HP_PORT_READ *r, unsigned int reason)
{
    switch (reason) {
    case CM_HP_ELIG_NOT_EXCLUSIVE: r->Exclusive = 0; break;
    case CM_HP_ELIG_NOT_PUBLISHED: r->Published = 0; break;
    case CM_HP_ELIG_NO_CAP: r->CapFound = 0; break;
    case CM_HP_ELIG_NOT_PORT:
        r->PcieFlags = (unsigned short)(r->PcieFlags & ~0xF0U);
        break;
    case CM_HP_ELIG_NO_SLOT:
        r->PcieFlags = (unsigned short)(r->PcieFlags & ~0x100U);
        break;
    case CM_HP_ELIG_NOT_HOTPLUG: r->SlotCap &= ~0x40UL; break;
    case CM_HP_ELIG_POWER_CTL: r->SlotCap |= 2UL; break;
    case CM_HP_ELIG_NO_WINDOW: r->MemWin = 0x70008000UL; break;
    }
}

/* IRQL: host only; no lock. */
static void test_ports(void)
{
    CM_HP_PORT_READ r;
    CM_HP_PORT_READ reads[32];
    unsigned long locations[32];
    unsigned long ports[17];
    unsigned long over;
    unsigned int i;
    unsigned int j;
    const char *w;
    const char *words[9] = { "ok", "not-exclusive", "not-published",
        "no-cap", "not-port", "no-slot", "not-hotplug", "power-ctl",
        "no-window" };

    r = good();
    CHECK_EQ(CmHpEligible(&r), CM_HP_ELIG_OK, "root port");
    r.PcieFlags = 0x160;
    CHECK_EQ(CmHpEligible(&r), CM_HP_ELIG_OK, "downstream port");
    for (i = 0; i < 16; i++) {
        r.PcieFlags = (unsigned short)(0x100U | (i << 4));
        CHECK_EQ(CmHpEligible(&r), (i == 4 || i == 6) ?
            CM_HP_ELIG_OK : CM_HP_ELIG_NOT_PORT, "all port type encodings");
    }
    for (i = 1; i <= 8; i++) {
        r = good();
        fault(&r, i);
        CHECK_EQ(CmHpEligible(&r), i, "isolated eligibility fault");
        for (j = i + 1; j <= 8; j++) {
            r = good();
            fault(&r, i);
            fault(&r, j);
            CHECK_EQ(CmHpEligible(&r), i, "earlier fault wins");
        }
    }
    r = good();
    r.MemWin = 0x80008000UL;
    CHECK_EQ(CmHpEligible(&r), CM_HP_ELIG_OK, "equal memory base and limit");
    r.MemWin = 0x70008000UL;
    CHECK_EQ(CmHpEligible(&r), CM_HP_ELIG_NO_WINDOW, "limit below base");
    r.MemWin = 0x90008000UL;
    CHECK_EQ(CmHpEligible(&r), CM_HP_ELIG_OK, "limit above base");
    r.MemWin = 0x800F800FUL;
    CHECK_EQ(CmHpEligible(&r), CM_HP_ELIG_OK, "reserved bits ignored");
    r.MemWin = 0;
    CHECK_EQ(CmHpEligible(&r), CM_HP_ELIG_OK, "zero base equals limit");
    r.MemWin = 0x8000800FUL;
    CHECK_EQ(CmHpEligible(&r), CM_HP_ELIG_OK, "fields compared, not raw halves");
    for (i = 0; i <= 9; i++) {
        w = CmHpEligWhy(i);
        CHECK(strcmp(w, i < 9 ? words[i] : "unknown") == 0, "reason words");
        while (*w) {
            CHECK((unsigned char)*w >= 32 && (unsigned char)*w <= 126,
                "printable ASCII log words");
            w++;
        }
    }
    for (i = 0; i < 32; i++) {
        reads[i] = good();
        locations[i] = 100 + i;
    }
    ports[16] = 999;
    CHECK_EQ(CmHpGrant(reads, locations, 32, 0, ports, 16, &over), 16,
        "grant capped at 16");
    CHECK_EQ(over, 16, "overflow eligible count");
    CHECK_EQ(ports[16], 999, "grant output bound");
    for (i = 0; i < 16; i++) CHECK_EQ(ports[i], 100 + i, "grant order");
    CHECK_EQ(CmHpGrant(reads, locations, 32, 0x80000005UL, ports, 16,
        &over), 16, "skip first third and bit 31");
    CHECK_EQ(over, 13, "skipped ports not overflow");
    CHECK_EQ(ports[0], 101, "first skip");
    CHECK_EQ(ports[1], 103, "third skip");
    CHECK_EQ(CmHpGrant(reads, locations, 32, 0x7FFFFFFFUL, ports, 16,
        &over), 1, "only member 31 retained");
    CHECK_EQ(ports[0], 131, "member 31 location");
    CHECK_EQ(CmHpGrant(reads, locations, 32, 0xFFFFFFFFUL, ports, 16,
        &over), 0, "all skipped");
    CHECK_EQ(CmHpGrant(reads, locations, 32, 0, ports, 0, &over), 0,
        "no output capacity");
    CHECK_EQ(over, 32, "zero capacity overflow");
    for (i = 0; i < 32; i++) reads[i].Exclusive = 0;
    CHECK_EQ(CmHpGrant(reads, locations, 32, 0, ports, 16, &over), 0,
        "none eligible");
    CHECK_EQ(over, 0, "no ineligible overflow");
    CHECK_EQ(CmHpGrant(0, 0, 0, 0, 0, 0, &over), 0, "empty input");
}

/* Compare fields rather than padding, which a structure copy need not keep.
 * IRQL: host only; no lock. */
static unsigned int same_table(const CM_HP_TABLE *a, const CM_HP_TABLE *b)
{
    unsigned int i;

    for (i = 0; i < CM_HP_PUB_MAX; i++) {
        if (a->Entries[i].Location != b->Entries[i].Location ||
            a->Entries[i].Generation != b->Entries[i].Generation ||
            a->Entries[i].PendingGeneration != b->Entries[i].PendingGeneration ||
            a->Entries[i].State != b->Entries[i].State) return 0;
    }
    return 1;
}

/* IRQL: host only; no lock. */
static void test_events(void)
{
    CM_HP_TABLE t;
    CM_HP_TABLE before;
    unsigned long generation;
    unsigned long location;
    unsigned long cursor;
    unsigned int q;

    CHECK_EQ(CmHpTableInit(&t), CM_HP_ACT_NONE, "init action");
    CHECK(CmHpEmpty(&t), "initially empty");
    before = t;
    CHECK_EQ(CmHpOnPlaced(&t, 42, 1, 0), CM_HP_ACT_LOG, "Start off");
    CHECK(same_table(&t, &before), "Start off unchanged");
    CHECK_EQ(CmHpOnPlaced(&t, 42, 1, 1), CM_HP_ACT_PUBLISH, "Start on");
    CHECK(CmHpEmpty(&t), "no reservation before answer");
    CHECK_EQ(CmHpOnGone(&t, 42, 1), CM_HP_ACT_LOG, "unpublished GONE");
    CHECK_EQ(CmHpPublishAnswer(&t, 42, 1, CM_HP_ANS_REFUSED),
        CM_HP_ACT_LOG, "refused");
    CHECK_EQ(CmHpPublishAnswer(&t, 42, 1, CM_HP_ANS_NO_HOST),
        CM_HP_ACT_LOG, "no host");
    CHECK(CmHpEmpty(&t), "failed publications not kept");
    CHECK_EQ(CmHpPublishAnswer(&t, 42, 1, CM_HP_ANS_OK), CM_HP_ACT_NONE,
        "publish accepted");
    CHECK_EQ(t.Entries[0].Generation, 1, "published generation");
    CHECK_EQ(t.Entries[0].State, CM_HP_PUBLISHED, "published state");
    before = t;
    CHECK_EQ(CmHpOnPlaced(&t, 42, 2, 1), CM_HP_ACT_LOG, "duplicate placed");
    CHECK_EQ(CmHpOnPlaced(&t, 42, 2, 0), CM_HP_ACT_LOG, "Start off occupied");
    CHECK_EQ(CmHpOnGone(&t, 42, 2), CM_HP_ACT_LOG, "wrong generation");
    CHECK(same_table(&t, &before), "duplicates unchanged");
    CHECK_EQ(CmHpQueryAnswer(&t, 42, CM_HP_Q_GONE, &generation),
        CM_HP_ACT_LOG, "query cannot free published node");
    CHECK_EQ(generation, 0, "no generation on the LOG path");
    CHECK_EQ(CmHpQueryAnswer(&t, 42, CM_HP_Q_NEVER, &generation),
        CM_HP_ACT_LOG, "NEVER cannot free published node");
    CHECK_EQ(CmHpOnGone(&t, 42, 1), CM_HP_ACT_WITHDRAW, "published GONE");
    CHECK_EQ(CmHpOnGone(&t, 42, 1), CM_HP_ACT_LOG, "duplicate GONE held");
    CHECK_EQ(CmHpOnPlaced(&t, 42, 2, 1), CM_HP_ACT_NONE, "pending only");
    CHECK_EQ(CmHpOnPlaced(&t, 42, 3, 1), CM_HP_ACT_NONE, "pending replaced");
    CHECK_EQ(t.Entries[0].PendingGeneration, 3, "latest pending");
    CHECK_EQ(CmHpOnGone(&t, 42, 1), CM_HP_ACT_LOG, "withdrawn generation GONE again");
    CHECK_EQ(CmHpOnGone(&t, 42, 2), CM_HP_ACT_LOG, "old pending GONE");
    CHECK_EQ(CmHpQueryAnswer(&t, 42, CM_HP_Q_HELD, &generation),
        CM_HP_ACT_NONE, "hold blocks pending");
    CHECK_EQ(generation, 0, "no publish generation while held");
    CHECK_EQ(CmHpQueryAnswer(&t, 42, CM_HP_Q_GONE, &generation),
        CM_HP_ACT_PUBLISH, "gone releases pending");
    CHECK_EQ(generation, 3, "released latest generation");
    CHECK_EQ(CmHpQueryAnswer(&t, 42, CM_HP_Q_GONE, &generation),
        CM_HP_ACT_LOG, "exactly one publish");
    CHECK(CmHpEmpty(&t), "release awaits publish answer");

    for (q = CM_HP_Q_GONE; q <= CM_HP_Q_NEVER; q += 2) {
        CmHpTableInit(&t);
        CHECK_EQ(CmHpPublishAnswer(&t, 42, 4, CM_HP_ANS_HELD),
            CM_HP_ACT_NONE, "publish answered HELD");
        CHECK_EQ(t.Entries[0].State, CM_HP_HELD_PENDING, "HELD pending state");
        CHECK_EQ(CmHpQueryAnswer(&t, 42, q, &generation),
            CM_HP_ACT_PUBLISH, "gone or never releases HELD answer");
        CHECK_EQ(generation, 4, "HELD answer generation");
        CmHpPublishAnswer(&t, 42, 4, CM_HP_ANS_OK);
        CmHpOnGone(&t, 42, 4);
        CHECK_EQ(CmHpQueryAnswer(&t, 42, CM_HP_Q_HELD, &generation),
            CM_HP_ACT_NONE, "HELD stays held");
        CHECK(!CmHpEmpty(&t), "held prevents empty");
        CHECK_EQ(CmHpOnPlaced(&t, 42, 5, 1), CM_HP_ACT_NONE, "replacement");
        CHECK_EQ(CmHpOnGone(&t, 42, 5), CM_HP_ACT_NONE, "pending GONE drops");
        CHECK_EQ(t.Entries[0].State, CM_HP_HELD, "pending cancelled");
        CHECK_EQ(CmHpQueryAnswer(&t, 42, q, &generation), CM_HP_ACT_NONE,
            "cancelled pending not published");
        CHECK_EQ(generation, 0, "cancelled generation absent");
        CHECK(CmHpEmpty(&t), "cleared held entry");
    }
    CHECK_EQ(CmHpQueryAnswer(&t, 99, CM_HP_Q_NEVER, &generation),
        CM_HP_ACT_LOG, "unknown query location");
    CmHpPublishAnswer(&t, 7, 1, CM_HP_ANS_HELD);
    CHECK_EQ(CmHpQueryAnswer(&t, 7, 99, &generation), CM_HP_ACT_LOG,
        "unknown query answer");
    before = t;
    CHECK_EQ(CmHpOnPlaced(&t, 7, 2, 0), CM_HP_ACT_LOG,
        "Start off leaves pending unchanged");
    CHECK(same_table(&t, &before), "pending unchanged without Start");
    CHECK_EQ(CmHpPublishAnswer(&t, 7, 2, CM_HP_ANS_HELD), CM_HP_ACT_NONE,
        "HELD answer updates existing entry");
    CHECK_EQ(t.Entries[0].PendingGeneration, 2, "updated HELD generation");
    CmHpPublishAnswer(&t, 8, 1, CM_HP_ANS_OK);
    CmHpOnGone(&t, 8, 1);
    CmHpPublishAnswer(&t, 9, 1, CM_HP_ANS_OK);
    cursor = 0;
    CHECK_EQ(CmHpNextQuery(&t, &cursor, &location), 1, "pending query");
    CHECK_EQ(location, 7, "pending query location");
    CHECK_EQ(CmHpNextQuery(&t, &cursor, &location), 1, "held query");
    CHECK_EQ(location, 8, "held query location");
    CHECK_EQ(CmHpNextQuery(&t, &cursor, &location), 0, "published skipped");
    CHECK_EQ(CmHpNextQuery(&t, &cursor, &location), 0, "cursor exhausted");
    CHECK_EQ(CmHpPublishAnswer(&t, 7, 2, CM_HP_ANS_OK), CM_HP_ACT_NONE,
        "OK answer updates existing entry");
    CHECK_EQ(t.Entries[0].Generation, 2, "existing published generation");
    CHECK_EQ(t.Entries[0].PendingGeneration, 0, "published clears pending");
    cursor = ULONG_MAX;
    CHECK_EQ(CmHpNextQuery(&t, &cursor, &location), 0, "cursor beyond table");
}

/* IRQL: host only; no lock. */
static void test_capacity_teardown(void)
{
    CM_HP_TABLE t;
    CM_HP_TABLE before;
    unsigned long location;
    unsigned long generation;
    unsigned int i;

    CmHpTableInit(&t);
    for (i = 0; i < CM_HP_PUB_MAX; i++) {
        CHECK_EQ(CmHpPublishAnswer(&t, i, i + 1, CM_HP_ANS_OK),
            CM_HP_ACT_NONE, "fill table");
    }
    before = t;
    CHECK_EQ(CmHpOnPlaced(&t, 100, 1, 1), CM_HP_ACT_FULL,
        "full table: not published");
    CHECK(same_table(&t, &before), "full PLACED changes nothing");
    CHECK_EQ(CmHpPublishAnswer(&t, 100, 1, CM_HP_ANS_OK), CM_HP_ACT_FULL,
        "full successful publication");
    CHECK_EQ(CmHpPublishAnswer(&t, 100, 1, CM_HP_ANS_HELD), CM_HP_ACT_FULL,
        "full held publication");
    CHECK(same_table(&t, &before), "full retains nothing new");
    CHECK_EQ(CmHpOnGone(&t, 0, 1), CM_HP_ACT_WITHDRAW, "location zero valid");
    CHECK_EQ(CmHpOnPlaced(&t, 0, 99, 1), CM_HP_ACT_NONE, "pending before stop");
    for (i = 1; i < CM_HP_PUB_MAX; i++) {
        CHECK_EQ(CmHpTeardownStep(&t, &location), CM_HP_ACT_WITHDRAW,
            "all withdrawals precede queries");
        CHECK_EQ(location, i, "withdrawal order");
    }
    CHECK_EQ(CmHpTeardownStep(&t, &location), CM_HP_ACT_QUERY, "query pending");
    CHECK_EQ(location, 0, "first held location");
    CHECK_EQ(t.Entries[0].State, CM_HP_HELD, "teardown drops pending");
    CHECK_EQ(t.Entries[0].PendingGeneration, 0, "pending generation dropped");
    CHECK_EQ(CmHpQueryAnswer(&t, 0, CM_HP_Q_HELD, &generation), CM_HP_ACT_NONE,
        "teardown host still holds");
    CHECK(!CmHpEmpty(&t), "held node keeps handle");
    CHECK_EQ(CmHpTeardownStep(&t, &location), CM_HP_ACT_QUERY, "held retry");
    CHECK_EQ(location, 0, "retry same held node");
    for (i = 0; i < CM_HP_PUB_MAX; i++) {
        CHECK_EQ(CmHpTeardownStep(&t, &location), CM_HP_ACT_QUERY, "query each");
        CHECK_EQ(location, i, "query order after removal");
        CHECK_EQ(CmHpQueryAnswer(&t, location, CM_HP_Q_GONE, &generation),
            CM_HP_ACT_NONE, "no publication at teardown");
        CHECK_EQ(generation, 0, "no pending at teardown");
    }
    CHECK(CmHpEmpty(&t), "teardown empty");
    CHECK_EQ(CmHpTeardownStep(&t, &location), CM_HP_ACT_NONE, "teardown done");
    CHECK_EQ(CmHpPublishAnswer(&t, 100, 7, CM_HP_ANS_OK), CM_HP_ACT_NONE,
        "freed entry reused");
}

/* IRQL: host only; no lock. */
static void test_config(void)
{
    unsigned char from[256];
    unsigned char out[258];
    unsigned int ok;
    unsigned long i;

    CHECK(CmHpReadOk(0, 256), "whole configuration");
    CHECK(CmHpReadOk(252, 4), "read last dword");
    CHECK(!CmHpReadOk(253, 4), "read past end");
    CHECK(!CmHpReadOk(0, 0), "empty read");
    CHECK(CmHpReadOk(255, 1), "last byte");
    CHECK(!CmHpReadOk(256, 1), "offset 256");
    CHECK(!CmHpReadOk(257, 1), "offset over 256");
    CHECK(!CmHpReadOk(0, 257), "length over 256");
    CHECK(!CmHpReadOk(ULONG_MAX, 4), "offset wrap");
    CHECK(!CmHpReadOk(4, ULONG_MAX), "length wrap");
    CHECK_EQ(CmHpTransferResult(1, 0, 0, 4), CM_HP_XFER_NEXT, "try next grant on range denial");
    CHECK_EQ(CmHpTransferResult(0, 1, 4, 4), CM_HP_XFER_DONE, "complete number or restore");
    CHECK_EQ(CmHpTransferResult(0, 1, 2, 4), CM_HP_XFER_FAIL, "short write never retried");
    CHECK_EQ(CmHpTransferResult(1, 0, 1, 4), CM_HP_XFER_FAIL, "possibly changed write never retried");
    CHECK_EQ(CmHpTransferResult(0, 0, 0, 4), CM_HP_XFER_FAIL, "unknown error never retried");

    CHECK_EQ(CmHpWriteOk(252, 4), CM_HP_W_OK, "write last dword");
    CHECK_EQ(CmHpWriteOk(253, 4), CM_HP_W_PARAM, "write past end");
    CHECK_EQ(CmHpWriteOk(1, 2), CM_HP_W_PARAM, "misaligned word");
    CHECK_EQ(CmHpWriteOk(2, 4), CM_HP_W_PARAM, "misaligned dword");
    CHECK_EQ(CmHpWriteOk(254, 2), CM_HP_W_OK, "last word");
    CHECK_EQ(CmHpWriteOk(255, 1), CM_HP_W_OK, "last byte");
    CHECK_EQ(CmHpWriteOk(256, 1), CM_HP_W_PARAM, "write offset 256");
    CHECK_EQ(CmHpWriteOk(257, 1), CM_HP_W_PARAM, "write offset over 256");
    CHECK_EQ(CmHpWriteOk(0, 256), CM_HP_W_PARAM, "write length 256");
    CHECK_EQ(CmHpWriteOk(0, 257), CM_HP_W_PARAM, "write length over 256");
    CHECK_EQ(CmHpWriteOk(0, 3), CM_HP_W_PARAM, "write length 3");
    CHECK_EQ(CmHpWriteOk(0, 0), CM_HP_W_PROBE, "probe");
    CHECK_EQ(CmHpWriteOk(ULONG_MAX, 0), CM_HP_W_PROBE, "probe ignores offset");
    CHECK_EQ(CmHpWriteOk(ULONG_MAX, 1), CM_HP_W_PARAM, "write offset wrap");
    CHECK_EQ(CmHpWriteOk(0, ULONG_MAX), CM_HP_W_PARAM, "write length wrap");
    for (i = 0; i < 256; i++) from[i] = (unsigned char)i;
    memset(out, 0xAA, sizeof(out));
    CmHpSlice(from, 256, 252, 4, out + 1, &ok);
    CHECK_EQ(ok, 1, "slice exact read end");
    CHECK(memcmp(out + 1, from + 252, 4) == 0, "slice from offset zero read");
    CHECK_EQ(out[0], 0xAA, "slice leading guard");
    CHECK_EQ(out[5], 0xAA, "slice trailing guard");
    CmHpSlice(from, 255, 252, 4, out + 1, &ok);
    CHECK_EQ(ok, 0, "short read fails");
    for (i = 1; i <= 4; i++) CHECK_EQ(out[i], 0, "short read zeros all");
    CHECK_EQ(out[5], 0xAA, "zeroing bound");
    CmHpSlice(0, 0, 1, 256, out + 1, &ok);
    CHECK_EQ(ok, 0, "no bytes before offset");
    for (i = 1; i <= 256; i++) CHECK_EQ(out[i], 0, "failed full slice zeroed");
    CHECK_EQ(out[257], 0xAA, "full zeroing bound");
    CmHpSlice(0, 0, ULONG_MAX, 2, out, &ok);
    CHECK_EQ(ok, 0, "slice sum cannot wrap");
    CmHpSlice(from, 256, 0, 256, out, &ok);
    CHECK_EQ(ok, 1, "whole configuration slice");
    CHECK(memcmp(from, out, 256) == 0, "whole slice bytes");
}

/* IRQL: host only; no lock. */
int main(void)
{
    RdcuHostNoDialogs();
    {
    test_fact();
    test_ports();
    test_events();
    test_capacity_teardown();
    test_config();
    test_tunnel_services();
    printf("test_cm_hpp: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
