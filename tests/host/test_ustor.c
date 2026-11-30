/*
 * test_ustor.c - the host test of rdcu_ustor.c: usbstor kept a boot driver
 * when the system disk is behind this driver (design record 0058, sections
 * 3, 4 and 8). The objects are addresses of this file's own variables, so
 * every match is by identity; no fact is a serial number.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include "../wdm/rdcu_ustor.h"
#include "test_harness.h"

/* Stand-ins for device objects: only their addresses are used. */
static int lunA0, lunA1, lunB0, lunC0, idePdo, otherPdo, filterObj;
static int pdoA, pdoB, pdoC, pdoD;

static const void *listA[2];    /* stick A: two logical units     */
static const void *listB[1];    /* stick B, on another controller */
static const void *listC[1];    /* stick C                        */
static const void *listLong[17];

static void lists_init(void)
{
    ULONG i;

    listA[0] = &lunA0;
    listA[1] = &lunA1;
    listB[0] = &lunB0;
    listC[0] = &lunC0;
    for (i = 0; i < 17; i++) {
        listLong[i] = &otherPdo;
    }
    listLong[16] = &lunA0;
}

static RDCU_USTOR_OWNER live(const void *self, ULONG gen,
                             const void * const *objs, ULONG count)
{
    RDCU_USTOR_OWNER o;

    o.Listed = 1;
    o.PnpStarted = 1;
    o.RemoveReceived = 0;
    o.Surprised = 0;
    o.Closing = 0;
    o.Deleted = 0;
    o.Dormant = 0;
    o.Ghost = 0;
    o.Generation = gen;
    o.Count = count;
    o.Objects = objs;
    o.Self = self;
    return o;
}

/* The match over a table, as the driver makes it controller by
 * controller. */
static RDCU_USTOR_MATCH match(const RDCU_USTOR_OWNER *t, ULONG n,
                              const void *target)
{
    RDCU_USTOR_MATCH m;
    ULONG i;

    RdcuUstorMatchInit(&m);
    for (i = 0; i < n; i++) {
        RdcuUstorMatchStep(&m, &t[i], target);
    }
    return m;
}

/* The facts of a look that writes: a USB system disk behind this driver,
 * usbstor's logical unit, the value 3. */
static RDCU_USTOR_FACTS good(void)
{
    RDCU_USTOR_FACTS f;

    f.Nt = 1;
    f.Routines = 1;
    f.Major = 5;
    f.LinkFollowed = 1;
    f.DevNumOk = 1;
    f.DevNumBytes = 12;
    f.DevNumType = 7;
    f.DescOk = 1;
    f.DescBytes = 103;
    f.BusType = 7;
    f.TargetOk = 1;
    f.TargetList = 1;
    f.TargetCount = 1;
    f.TargetObject = 1;
    f.Matches = 1;
    f.Usbstor = 1;
    f.ValueOk = 1;
    f.ValueType = 4;
    f.ValueBytes = 4;
    f.Value = 3;
    f.Admitted = 1;
    return f;
}

static void test_list_kept(void)
{
    CHECK_EQ(RdcuUstorListKept(1, 1, 1), 1, "one logical unit: kept");
    CHECK_EQ(RdcuUstorListKept(1, 1, 2), 1, "two logical units: kept");
    CHECK_EQ(RdcuUstorListKept(1, 1, 16), 1, "16: kept");
    CHECK_EQ(RdcuUstorListKept(1, 1, 17), 0, "17: too long, not kept");
    CHECK_EQ(RdcuUstorListKept(1, 1, 0), 0, "an empty list: not kept");
    CHECK_EQ(RdcuUstorListKept(1, 0, 1), 0, "a null list: not kept");
    CHECK_EQ(RdcuUstorListKept(0, 1, 1), 0, "a failed request: not kept");
    CHECK_EQ(RdcuUstorListKept(0, 0, 0), 0, "nothing: not kept");
}

static void test_owner(void)
{
    RDCU_USTOR_OWNER o;

    o = live(&pdoA, 1, listA, 2);
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &lunA0), 1, "logical unit 0 held");
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &lunA1), 1, "logical unit 1 held");
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &lunB0), 0, "another stick's unit");
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &idePdo), 0, "an IDE disk's PDO");
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &filterObj), 0,
             "a filter's object answered in place of a PDO");
    CHECK_EQ(RdcuUstorOwnerCounts(&o, NULL), 0, "a null target");
    CHECK_EQ(RdcuUstorOwnerCounts(NULL, &lunA0), 0, "a null owner");
    o.Listed = 0;
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &lunA0), 0, "not listed");
    o = live(&pdoA, 1, listA, 2);
    o.PnpStarted = 0;
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &lunA0), 0, "not started");
    o = live(&pdoA, 1, listA, 2);
    o.RemoveReceived = 1;
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &lunA0), 0, "removed");
    o = live(&pdoA, 1, listA, 2);
    o.Surprised = 1;
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &lunA0), 0, "surprise-removed");
    o = live(&pdoA, 1, listA, 2);
    o.Closing = 1;
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &lunA0), 0, "stopping");
    o = live(&pdoA, 1, listA, 2);
    o.Deleted = 1;
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &lunA0), 0, "deleted");
    o = live(&pdoA, 1, listA, 2);
    o.Dormant = 1;
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &lunA0), 0, "dormant");
    o = live(&pdoA, 1, listA, 2);
    o.Ghost = 1;
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &lunA0), 0, "a ghost");
    o = live(&pdoA, 1, NULL, 0);
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &lunA0), 0, "no list kept");
    o = live(&pdoA, 1, listA, 0);
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &lunA0), 0, "a list of none");
    o = live(&pdoA, 1, listLong, 17);
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &lunA0), 0,
             "a count past the most kept is not read");
    o = live(&pdoA, 1, listA, 1);
    CHECK_EQ(RdcuUstorOwnerCounts(&o, &lunA1), 0,
             "only the first Count objects are read");
}

static void test_match(void)
{
    RDCU_USTOR_OWNER t[4];
    RDCU_USTOR_MATCH m;

    /* Two controllers: stick A (two units) behind the first, stick B
     * behind the second; the same serial number or none would change
     * nothing, since none is read. */
    t[0] = live(&pdoA, 7, listA, 2);
    t[1] = live(&pdoB, 8, listB, 1);
    m = match(t, 2, &lunA1);
    CHECK_EQ(m.Count, 1, "unit 1 of stick A: one match");
    CHECK(m.Self == &pdoA, "stick A's PDO noted");
    CHECK_EQ(m.Generation, 7, "its generation noted");
    m = match(t, 2, &lunB0);
    CHECK_EQ(m.Count, 1, "stick B on the other controller: one match");
    CHECK(m.Self == &pdoB, "stick B's PDO noted");
    m = match(t, 2, &idePdo);
    CHECK_EQ(m.Count, 0, "an IDE system disk: no match");
    m = match(t, 2, &otherPdo);
    CHECK_EQ(m.Count, 0,
             "a USB system disk behind another controller driver: none");
    /* The same object in two lists (a list not yet replaced after a
     * device moved): more than one, no write. */
    t[2] = live(&pdoC, 9, listA, 1);
    m = match(t, 3, &lunA0);
    CHECK_EQ(m.Count, 2, "the same unit in two live lists");
    /* Three controllers, the third's stick stopped. */
    t[2] = live(&pdoC, 9, listC, 1);
    t[2].Closing = 1;
    m = match(t, 3, &lunC0);
    CHECK_EQ(m.Count, 0, "a stopped stick's list does not count");
    t[3] = live(&pdoD, 10, NULL, 0);
    m = match(t, 4, &lunA0);
    CHECK_EQ(m.Count, 1, "a PDO with no list among them");
    m = match(t, 0, &lunA0);
    CHECK_EQ(m.Count, 0, "no PDO at all");
}

static void test_admit(void)
{
    RDCU_USTOR_OWNER t[2];
    RDCU_USTOR_MATCH first, again;

    t[0] = live(&pdoA, 7, listA, 2);
    t[1] = live(&pdoB, 8, listB, 1);
    first = match(t, 2, &lunA0);
    again = match(t, 2, &lunA0);
    CHECK_EQ(RdcuUstorAdmitted(&first, &again), 1, "unchanged: admitted");
    /* A new list: a rebinding or a restart between the two. */
    t[0].Generation = 11;
    again = match(t, 2, &lunA0);
    CHECK_EQ(RdcuUstorAdmitted(&first, &again), 0, "a new generation");
    /* Removed between the two. */
    t[0] = live(&pdoA, 7, listA, 2);
    t[0].RemoveReceived = 1;
    again = match(t, 2, &lunA0);
    CHECK_EQ(RdcuUstorAdmitted(&first, &again), 0, "removed meanwhile");
    t[0] = live(&pdoA, 7, listA, 2);
    t[0].Surprised = 1;
    again = match(t, 2, &lunA0);
    CHECK_EQ(RdcuUstorAdmitted(&first, &again), 0, "surprise-removed");
    /* Its list dropped (a stop). */
    t[0] = live(&pdoA, 7, NULL, 0);
    again = match(t, 2, &lunA0);
    CHECK_EQ(RdcuUstorAdmitted(&first, &again), 0, "the list dropped");
    /* Another PDO now holds it too. */
    t[0] = live(&pdoA, 7, listA, 2);
    t[1] = live(&pdoB, 8, listA, 1);
    again = match(t, 2, &lunA0);
    CHECK_EQ(RdcuUstorAdmitted(&first, &again), 0, "two hold it now");
    /* Another PDO alone holds it: a different self. */
    t[0] = live(&pdoA, 7, listB, 1);
    t[1] = live(&pdoB, 7, listA, 2);
    again = match(t, 2, &lunA0);
    CHECK_EQ(again.Count, 1, "one holds it");
    CHECK_EQ(RdcuUstorAdmitted(&first, &again), 0, "but not the noted PDO");
    /* A first match that was not one. */
    RdcuUstorMatchInit(&first);
    RdcuUstorMatchInit(&again);
    CHECK_EQ(RdcuUstorAdmitted(&first, &again), 0, "no first match");
}

static void test_value(void)
{
    CHECK_EQ(RdcuUstorValueWants(1, 4, 4, 3), 1, "demand start: written");
    CHECK_EQ(RdcuUstorValueWants(1, 4, 4, 1), 1, "system start: written");
    CHECK_EQ(RdcuUstorValueWants(1, 4, 4, 4), 1, "disabled: written");
    CHECK_EQ(RdcuUstorValueWants(1, 4, 4, 0), 0, "already 0: not written");
    CHECK_EQ(RdcuUstorValueWants(0, 4, 4, 3), 0, "not read: not written");
    CHECK_EQ(RdcuUstorValueWants(1, 1, 4, 3), 0, "a REG_SZ: not written");
    CHECK_EQ(RdcuUstorValueWants(1, 3, 4, 3), 0, "binary: not written");
    CHECK_EQ(RdcuUstorValueWants(1, 4, 2, 3), 0, "two bytes: not written");
    CHECK_EQ(RdcuUstorValueWants(1, 4, 8, 3), 0, "eight bytes: not written");
}

static void test_verdict(void)
{
    RDCU_USTOR_FACTS f;

    f = good();
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_WRITE, "every fact holds");

    f = good(); f.Nt = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NOT_NT, "98 SE, ME, 95");
    f = good(); f.Routines = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NO_ROUTINE,
             "a routine not found (no helper)");
    f = good(); f.Major = 4;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NOT_NT5, "NT 4.0");
    f = good(); f.Major = 6;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NOT_NT5, "Vista");
    f = good(); f.Major = 3;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NOT_NT5, "NT 3.x");
    f = good(); f.LinkFollowed = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NO_LINK, "link not followed");
    f = good(); f.DevNumOk = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_DEVNUM, "device number fails");
    f = good(); f.DevNumBytes = 8;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_DEVNUM, "a short answer");
    f = good(); f.DevNumType = 2;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_DEVNUM, "not a disk");
    f = good(); f.DescOk = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_DESCRIPTOR, "descriptor fails");
    f = good(); f.DescBytes = 31;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_DESCRIPTOR,
             "short of BusType's end");
    f = good(); f.DescBytes = 32;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_WRITE, "to BusType's end");
    f = good(); f.BusType = 3;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NOT_USB, "an IDE disk (ATA)");
    f = good(); f.BusType = 1;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NOT_USB, "a SCSI disk");
    f = good(); f.TargetOk = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_TARGET, "target relation fails");
    f = good(); f.TargetList = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_TARGET, "a null list");
    f = good(); f.TargetCount = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_TARGET, "a count of 0");
    f = good(); f.TargetCount = 2;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_TARGET, "a count of 2");
    f = good(); f.TargetObject = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_TARGET, "a null object");
    f = good(); f.Matches = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NO_MATCH, "no match");
    f = good(); f.Matches = 2;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_MANY, "two matches");
    f = good(); f.Usbstor = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NOT_USBSTOR,
             "a logical unit of another driver");
    f = good(); f.ValueOk = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_VALUE, "value missing");
    f = good(); f.ValueType = 1;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_VALUE, "not a REG_DWORD");
    f = good(); f.ValueBytes = 2;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_VALUE, "another size");
    f = good(); f.Value = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_VALUE_ZERO, "already 0");
    f = good(); f.Admitted = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NOT_ADMITTED,
             "the second match failed");

    /* The order: the first failing step is the one named. */
    f = good(); f.Nt = 0; f.Routines = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NOT_NT, "NT before routines");
    f = good(); f.Routines = 0; f.Major = 4;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NO_ROUTINE,
             "routines before the version");
    f = good(); f.BusType = 3; f.Matches = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NOT_USB, "the bus before the match");
    f = good(); f.TargetOk = 0; f.Matches = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_TARGET,
             "the target before the match");
    f = good(); f.Matches = 0; f.Usbstor = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NO_MATCH,
             "the match before the driver name");
    f = good(); f.Usbstor = 0; f.ValueOk = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NOT_USBSTOR,
             "the driver name before the value");
    f = good(); f.Value = 0; f.Admitted = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_VALUE_ZERO,
             "already 0: no second match needed");
}

/* Whole looks: the facts the driver would gather in each configuration of
 * the record's section 8, with the match made over a table. Only the first
 * writes. */
static void test_configs(void)
{
    RDCU_USTOR_OWNER t[3];
    RDCU_USTOR_FACTS f;
    RDCU_USTOR_MATCH first, again;

    t[0] = live(&pdoA, 1, listA, 2);
    t[1] = live(&pdoB, 2, listB, 1);
    t[2] = live(&pdoC, 3, NULL, 0);

    /* The system disk is stick A's logical unit 1. */
    f = good();
    first = match(t, 3, &lunA1);
    again = match(t, 3, &lunA1);
    f.Matches = first.Count;
    f.Admitted = RdcuUstorAdmitted(&first, &again);
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_WRITE, "stick A, unit 1");

    /* An IDE system disk: the bus ends it, whatever the match. */
    f = good();
    f.BusType = 3;
    first = match(t, 3, &idePdo);
    f.Matches = first.Count;
    f.Admitted = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NOT_USB, "IDE system disk");

    /* A USB system disk behind another controller driver, an unrelated
     * stick behind this one. */
    f = good();
    first = match(t, 3, &otherPdo);
    f.Matches = first.Count;
    f.Admitted = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NO_MATCH,
             "USB disk on another controller");

    /* The list never reached the PDO (the upper stack completed the
     * request itself). */
    t[0] = live(&pdoA, 1, NULL, 0);
    f = good();
    first = match(t, 3, &lunA1);
    f.Matches = first.Count;
    f.Admitted = 0;
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NO_MATCH,
             "no list seen: fails closed");

    /* Removed between the match and the admission. */
    t[0] = live(&pdoA, 1, listA, 2);
    f = good();
    first = match(t, 3, &lunA0);
    t[0].RemoveReceived = 1;
    again = match(t, 3, &lunA0);
    f.Matches = first.Count;
    f.Admitted = RdcuUstorAdmitted(&first, &again);
    CHECK_EQ(RdcuUstorVerdict(&f), RDCU_USTOR_NOT_ADMITTED,
             "removed during the look");
}

/* The state of section 4. */
static void test_state(void)
{
    ULONG count, a, b;

    /* Two controllers; A stopped and started again (a rebalance). */
    count = 0;
    a = 0;
    b = 0;
    count = RdcuUstorCountStep(count, &a, 1);
    CHECK_EQ(count, 1, "A started: 1");
    count = RdcuUstorCountStep(count, &a, 1);
    CHECK_EQ(count, 1, "A started again after a stop: still 1");
    count = RdcuUstorCountStep(count, &b, 1);
    CHECK_EQ(count, 2, "B started: 2");
    count = RdcuUstorCountStep(count, &a, 0);
    CHECK_EQ(count, 1, "A removed: 1");
    CHECK_EQ(a, 0, "A's flag cleared");
    count = RdcuUstorCountStep(count, &a, 0);
    CHECK_EQ(count, 1, "A's removal seen twice lowers once");
    count = RdcuUstorCountStep(count, &b, 0);
    CHECK_EQ(count, 0, "B removed: none left");
    a = 0;
    count = RdcuUstorCountStep(count, &a, 0);
    CHECK_EQ(count, 0, "removed before any successful start: nothing");
    a = 1;
    count = RdcuUstorCountStep(0, &a, 0);
    CHECK_EQ(count, 0, "a count of 0 never goes below");

    /* The thread's end: a start that came while it was ending. */
    CHECK_EQ(RdcuUstorThreadAgain(1, 1, 0, 0, 0, 0), 1,
             "a start since, the device not made: goes on");
    CHECK_EQ(RdcuUstorThreadAgain(1, 1, 0, 0, 0, 1), 1,
             "a start after the last removal deleted the device: goes on");
    CHECK_EQ(RdcuUstorThreadAgain(1, 1, 0, 0, 1, 0), 1,
             "a start since, the look not done (no controller at its try)");
    CHECK_EQ(RdcuUstorThreadAgain(1, 1, 0, 0, 1, 1), 0,
             "a start since, all done: ends");
    CHECK_EQ(RdcuUstorThreadAgain(0, 1, 0, 0, 0, 0), 0,
             "no start since (routines never found): ends, no loop");
    CHECK_EQ(RdcuUstorThreadAgain(1, 0, 0, 0, 0, 0), 0,
             "the starter removed again: ends");
    CHECK_EQ(RdcuUstorThreadAgain(1, 1, 1, 0, 0, 0), 0, "the unload: ends");
    CHECK_EQ(RdcuUstorThreadAgain(1, 1, 0, 1, 0, 0), 0,
             "not NT 5: ends");
    /* Starts. */
    CHECK_EQ(RdcuUstorStartWants(0, 0, 0), 1, "the first start: a thread");
    CHECK_EQ(RdcuUstorStartWants(1, 0, 0), 0, "one runs already: none");
    CHECK_EQ(RdcuUstorStartWants(0, 1, 1), 0, "device made, look done");
    CHECK_EQ(RdcuUstorStartWants(0, 0, 1), 1,
             "back from zero: the device made again, no second look");
    CHECK_EQ(RdcuUstorStartWants(0, 1, 0), 1, "device made, look not done");
    /* Removals. */
    CHECK_EQ(RdcuUstorRemoveAfter(0, 0, 1, 1), RDCU_USTOR_AFTER_DELETE,
             "the last controller: the device deleted");
    CHECK_EQ(RdcuUstorRemoveAfter(0, 0, 0, 0), RDCU_USTOR_AFTER_NOTHING,
             "the last, no device made: nothing to delete");
    CHECK_EQ(RdcuUstorRemoveAfter(0, 0, 1, 0), RDCU_USTOR_AFTER_DELETE,
             "the last, look not done: the device still deleted");
    CHECK_EQ(RdcuUstorRemoveAfter(2, 0, 0, 0), RDCU_USTOR_AFTER_THREAD,
             "the thread's controller removed, others left: a new thread");
    CHECK_EQ(RdcuUstorRemoveAfter(1, 0, 1, 0), RDCU_USTOR_AFTER_THREAD,
             "others left, look not done: a new thread");
    CHECK_EQ(RdcuUstorRemoveAfter(1, 0, 1, 1), RDCU_USTOR_AFTER_NOTHING,
             "others left, all done: nothing");
    CHECK_EQ(RdcuUstorRemoveAfter(1, 1, 0, 0), RDCU_USTOR_AFTER_NOTHING,
             "another controller's removal, the thread still runs");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    lists_init();
    test_list_kept();
    test_owner();
    test_match();
    test_admit();
    test_value();
    test_verdict();
    test_configs();
    test_state();
    printf("test_ustor: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
