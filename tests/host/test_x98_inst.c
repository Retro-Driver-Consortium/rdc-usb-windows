/*
 * test_x98_inst.c - host regression test of installer fixes xHCI98 made
 * after its own update legs and one bench, as they stand in the pure rules of
 * src/installer/rdcu_inst_core.c. This project's own suite, written to hold
 * them; xHCI98's test_inst vectors did not arrive.
 *
 * - xHCI98's issue 23: an update reached the UAS disk driver only through
 *   disks plugged in. A devnode not present now that runs rdcuas is updated
 *   too on 2000 to 7, when its driver is older than the package's (or equal
 *   or newer with /force), and never on 98 SE and ME, on 8 to 10, with the
 *   UAS driver left out of the run, or for another service
 *   (inst_uas_absent_runs);
 * - the same issue: 8, 8.1 and 10 take no rdcuas at all, Windows' own UAS
 *   driver serving UAS disks through the bus (inst_uas_here);
 * - the same issue, on 98 SE: the UAS install was the run's second copying
 *   job, so Windows asked for its own CD; a job whose files were placed first
 *   copies nothing (inst_di_nocopy);
 * - xHCI98's issue 27 (HP 7-series laptops): the Intel port switchover is
 *   proposed only for a new listed controller with no value read yet, and
 *   written only after an install that succeeded, unanswered, not cancelled
 *   and not listing (inst_psw_propose, inst_psw_write_now).
 *
 * Built and run by tests/run-host-tests.ps1 with rdcu_inst_core.c.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_core.h"

static const INST_U32 PKG[4] = { 1, 0, 3, 0 };
static const INST_U32 OLDER[4] = { 1, 0, 2, 9 };
static const INST_U32 SAME[4] = { 1, 0, 3, 0 };
static const INST_U32 NEWER[4] = { 1, 0, 4, 0 };

/* An absent rdcuas devnode on 2000 to 7, every gate open, with this
 * version. */
static int absent(const INST_U32 v[4], int force)
{
    return inst_uas_absent_runs(1, INST_OS_FULL, 1, 1, 0, "rdcuas",
                                INST_VS_HAVE, v, PKG, force);
}

static void test_uas_absent(void)
{
    CHECK(absent(OLDER, 0) == 1, "absent: an older rdcuas devnode is updated");
    CHECK(absent(SAME, 0) == 0, "absent: a current one is not");
    CHECK(absent(NEWER, 0) == 0, "absent: a newer one is not");
    CHECK(absent(SAME, 1) == 1 && absent(NEWER, 1) == 1,
          "absent: with /force, a current or newer one too");
    CHECK(inst_uas_absent_runs(1, INST_OS_FULL, 1, 1, 0, "RDCUAS",
                               INST_VS_HAVE, OLDER, PKG, 0) == 1,
          "absent: the service named in any case");
    CHECK(inst_uas_absent_runs(0, INST_OS_FULL, 1, 1, 0, "rdcuas",
                               INST_VS_HAVE, OLDER, PKG, 0) == 0,
          "absent: not on 98 SE and ME");
    CHECK(inst_uas_absent_runs(1, INST_OS_CMONLY, 1, 1, 0, "rdcuas",
                               INST_VS_HAVE, OLDER, PKG, 0) == 0,
          "absent: not on 8 to 10");
    CHECK(inst_uas_absent_runs(1, INST_OS_FULL, 0, 1, 0, "rdcuas",
                               INST_VS_HAVE, OLDER, PKG, 0) == 0,
          "absent: not with the UAS driver out of the run");
    CHECK(inst_uas_absent_runs(1, INST_OS_FULL, 1, 0, 0, "rdcuas",
                               INST_VS_HAVE, OLDER, PKG, 0) == 0,
          "absent: not when its group's verdict is not OK");
    CHECK(inst_uas_absent_runs(1, INST_OS_FULL, 1, 1, 1, "rdcuas",
                               INST_VS_HAVE, OLDER, PKG, 0) == 0,
          "absent: a present devnode is the ordinary update's");
    CHECK(inst_uas_absent_runs(1, INST_OS_FULL, 1, 1, 0, "usbstor",
                               INST_VS_HAVE, OLDER, PKG, 0) == 0,
          "absent: another service is not touched");
    CHECK(inst_uas_absent_runs(1, INST_OS_FULL, 1, 1, 0, NULL,
                               INST_VS_HAVE, OLDER, PKG, 0) == 0,
          "absent: no service, nothing");
    CHECK(inst_uas_absent_runs(1, INST_OS_FULL, 1, 1, 0, "rdcuas",
                               INST_VS_ABSENT, OLDER, PKG, 0) == 0 &&
              inst_uas_absent_runs(1, INST_OS_FULL, 1, 1, 0, "rdcuas",
                                   INST_VS_UNREADABLE, OLDER, PKG, 0) == 0,
          "absent: a version not read updates nothing");
}

static void test_uas_here(void)
{
    CHECK(inst_uas_here(INST_OS_FULL) == 1, "here: 98 SE to 7 take rdcuas");
    CHECK(inst_uas_here(INST_OS_CMONLY) == 0,
          "here: 8 to 10 take none, Windows' own UAS driver serves");
    CHECK(inst_uas_here(INST_OS_REFUSED) == 0, "here: a refused system none");
}

static void test_di_nocopy(void)
{
    CHECK(inst_di_nocopy(0, 0, 1) == 1,
          "nocopy: a job whose files were placed first copies nothing");
    CHECK(inst_di_nocopy(0, 0, 0) == 0,
          "nocopy: an unplaced job of its own copies");
    CHECK(inst_di_nocopy(1, 1, 0) == 1,
          "nocopy: a controller job after the controller's copy");
    CHECK(inst_di_nocopy(1, 0, 0) == 0,
          "nocopy: a controller job before any copy copies");
}

static void test_psw(void)
{
    INST_VNOW unset[2];
    INST_VNOW set[2];

    memset(unset, 0, sizeof(unset));
    memset(set, 0, sizeof(set));
    set[1].State = 1;
    CHECK(inst_psw_propose(1, 0, 1, unset, 2) == 1,
          "psw: a new listed controller, nothing read set: proposed");
    CHECK(inst_psw_propose(0, 0, 1, unset, 2) == 0,
          "psw: not for a controller not newly listed");
    CHECK(inst_psw_propose(1, 0, 1, set, 2) == 0,
          "psw: not over a value already set");
    CHECK(inst_psw_propose(1, 1, 1, unset, 2) == 0,
          "psw: not when the machine-wide value is set");
    CHECK(inst_psw_propose(1, 0, 0, unset, 2) == 0,
          "psw: not when the scan failed");
    CHECK(inst_psw_write_now(1, 1, 0, 0, 0, 0) == 1,
          "psw: written after an install that succeeded");
    CHECK(inst_psw_write_now(0, 1, 0, 0, 0, 0) == 0, "psw: not unproposed");
    CHECK(inst_psw_write_now(1, 0, 0, 0, 0, 0) == 0,
          "psw: not after a failed install");
    CHECK(inst_psw_write_now(1, 1, 1, 0, 0, 0) == 0, "psw: not over an answer");
    CHECK(inst_psw_write_now(1, 1, 0, 1, 0, 0) == 0, "psw: not when listing");
    CHECK(inst_psw_write_now(1, 1, 0, 0, 1, 0) == 0, "psw: not when cancelled");
    CHECK(inst_psw_write_now(1, 1, 0, 0, 0, 1) == 0,
          "psw: not when the take stopped");
}

static INST_SETTLE_DIAG diag;

static void test_settle_snapshot(void)
{
    int i;

    memset(&diag, 0, sizeof(diag));
    inst_settle_diag_begin(&diag);
    inst_settle_diag_device(&diag, "USB\\A", INST_DN_STARTED, 99);
    inst_settle_diag_device(&diag, "USB\\B", 0, 0);
    CHECK(!inst_settle_diag_poll(&diag, 1, 1, 0), "first whole baseline");

    inst_settle_diag_begin(&diag);
    inst_settle_diag_device(&diag, "USB\\C", 0, 0);
    inst_settle_diag_note(&diag, INST_SD_ID, "USB\\PARENT");
    CHECK(inst_settle_diag_poll(&diag, 0, 2, 1), "log first failure");
    CHECK(strcmp(diag.LastId, "USB\\PARENT") == 0, "remember readable parent");

    inst_settle_diag_begin(&diag);
    inst_settle_diag_device(&diag, "USB\\C", 0, 0);
    inst_settle_diag_device(&diag, "USB\\A", INST_DN_HAS_PROBLEM, 43);
    CHECK(!inst_settle_diag_poll(&diag, 1, 3, 9999), "rate limit the next event");
    CHECK_EQ(diag.Last.Count, 3, "partial reading did not replace baseline");
    CHECK_EQ(diag.Last.Note[0].Reason, INST_SD_APPEARED, "new device");
    CHECK(strcmp(diag.Last.Note[0].Id, "USB\\C") == 0, "new ID");
    CHECK_EQ(diag.Last.Note[1].Reason, INST_SD_CHANGED, "changed status");
    CHECK(strcmp(diag.Last.Note[1].Id, "USB\\A") == 0, "changed ID");
    CHECK_EQ(diag.Last.Note[2].Reason, INST_SD_DISAPPEARED, "removed device");
    CHECK(strcmp(diag.LastId, "USB\\B") == 0, "removed ID");

    inst_settle_diag_begin(&diag);
    inst_settle_diag_device(&diag, "USB\\A", INST_DN_HAS_PROBLEM, 43);
    inst_settle_diag_device(&diag, "USB\\C", 0, 20);
    CHECK(inst_settle_diag_poll(&diag, 1, 4, 10001), "log at ten seconds");
    CHECK_EQ(diag.Last.Count, 1, "order alone has no device delta");
    CHECK_EQ(diag.Last.Note[0].Reason, INST_SD_OTHER, "order-only signature");
    CHECK(strcmp(diag.LastId, "USB\\B") == 0, "keep latest identifiable ID");

    inst_settle_diag_begin(&diag);
    inst_settle_diag_device(&diag, "USB\\A", INST_DN_HAS_PROBLEM, 28);
    for (i = 0; i < INST_SETTLE_SNAPSHOT; i++) {
        inst_settle_diag_device(&diag, "USB\\C", 0, 0);
    }
    CHECK_EQ(diag.Snapshot[diag.Current].Count, INST_SETTLE_SNAPSHOT,
             "bounded snapshots");
    CHECK(diag.Snapshot[diag.Current].Overflow, "snapshot truncated");
    CHECK(inst_settle_diag_poll(&diag, 1, 5, 20001), "log after interval");
    CHECK_EQ(diag.Last.Count, 1, "problem-only change");
    CHECK_EQ(diag.Last.Note[0].Reason, INST_SD_CHANGED, "problem changed");

    inst_settle_diag_begin(&diag);
    for (i = 0; i < INST_SETTLE_NOTES + 1; i++) {
        inst_settle_diag_note(&diag, INST_SD_STATUS, "USB\\A");
    }
    inst_settle_diag_note(&diag, INST_SD_LOCATE, "PCI\\CONTROLLER");
    CHECK_EQ(diag.Reading.Count, INST_SETTLE_NOTES, "bounded notes");
    CHECK_EQ(diag.Reading.Note[INST_SETTLE_NOTES - 1].Reason, INST_SD_LOCATE,
             "latest note retained at the bound");
    CHECK(strcmp(diag.LastId, "PCI\\CONTROLLER") == 0, "latest bounded ID");
}

static int settle_test_child(void *ctx, INST_U32 dn, INST_U32 *child)
{
    *child = 2;
    if (dn != 1) {
        return INST_TREE_NONE;
    }
    return *(int *)ctx == INST_SD_CHILD ? INST_TREE_ERROR : INST_TREE_OK;
}

static int settle_test_sibling(void *ctx, INST_U32 dn, INST_U32 *sibling)
{
    (void)dn;
    (void)sibling;
    return *(int *)ctx == INST_SD_SIBLING ? INST_TREE_ERROR : INST_TREE_NONE;
}

static int settle_test_id(void *ctx, INST_U32 dn, char *id, size_t cap)
{
    (void)dn;
    inst_copy(id, "USB\\CHILD", cap);
    return *(int *)ctx == INST_SD_ID ? INST_TREE_ERROR : INST_TREE_OK;
}

static int settle_test_status(void *ctx, INST_U32 dn, INST_U32 *status,
                              INST_U32 *problem)
{
    (void)dn;
    *status = INST_DN_STARTED;
    *problem = 0;
    return *(int *)ctx == INST_SD_STATUS ? INST_TREE_ERROR : INST_TREE_OK;
}

static void test_settle_walk(void)
{
    static const int failuresToTry[] = {
        INST_SD_CHILD, INST_SD_ID, INST_SD_STATUS, INST_SD_SIBLING,
        INST_SD_DEPTH, INST_SD_NODES
    };
    int failure;
    INST_TREE_OPS ops;
    unsigned i;

    ops.Ctx = &failure;
    ops.Child = settle_test_child;
    ops.Sibling = settle_test_sibling;
    ops.Id = settle_test_id;
    ops.Status = settle_test_status;
    memset(&diag, 0, sizeof(diag));
    for (i = 0; i < sizeof(failuresToTry) / sizeof(failuresToTry[0]); i++) {
        INST_U32 sig = INST_FNV_START;
        int expect = 0;
        int nodes;
        int depth;
        const char *id;

        failure = failuresToTry[i];
        nodes = failure == INST_SD_NODES ? INST_TREE_NODES : 0;
        depth = failure == INST_SD_DEPTH ? INST_TREE_DEPTH : 0;
        id = failure == INST_SD_STATUS || failure == INST_SD_SIBLING ?
             "USB\\CHILD" : "PCI\\PARENT";
        inst_settle_diag_begin(&diag);
        CHECK(!inst_tree_sig(&ops, 1, "PCI\\PARENT", depth, &sig, &expect,
                             &nodes, &diag), "failed walk stays incomplete");
        CHECK_EQ(diag.Reading.Count, 1, "one failed operation");
        CHECK_EQ(diag.Reading.Note[0].Reason, failure, "correct failed operation");
        CHECK(strcmp(diag.Reading.Note[0].Id, id) == 0, "correct operation ID");
    }
}

static void test_settle_switch(void)
{
    INST_OPTS opts;
    char err[140];
    char *ordinary[] = { "Setup", "/yes", "/force" };
    char *allow[] = { "Setup", "/yes", "-AllowUnsteady" };
    char *typo[] = { "Setup", "/allowunsteadyx" };
    char *value[] = { "Setup", "/log", "/allowunsteady" };

    CHECK(inst_parse_args(3, ordinary, &opts, err, sizeof(err)) == 0 &&
          !opts.AllowUnsteady, "ordinary unattended consent stays strict");
    CHECK(inst_parse_args(3, allow, &opts, err, sizeof(err)) == 0 &&
          opts.AllowUnsteady, "explicit switch is accepted");
    CHECK(inst_parse_args(2, typo, &opts, err, sizeof(err)) != 0 &&
          !opts.AllowUnsteady, "prefix lookalike is refused");
    CHECK(inst_parse_args(3, value, &opts, err, sizeof(err)) == 0 &&
          !opts.AllowUnsteady, "a log path is consumed as a value");
}

static void test_usb_storage(void)
{
    static const char uas[] = "USB\\Class_08&SubClass_06&Prot_62\0"
                              "USB\\Class_08&SubClass_06\0";
    static const char bulk[] = "USB\\Class_08&SubClass_06&Prot_50\0"
                               "USB\\Class_08\0";
    static const char other[] = "USB\\Class_08&SubClass_06&Prot_00\0";
    static const char hid[] = "USB\\Class_03\0";

    CHECK_EQ(inst_usb_storage(uas, sizeof(uas)), INST_USB_STORAGE_UAS,
             "protocol 62 is UAS");
    CHECK_EQ(inst_usb_storage(bulk, sizeof(bulk)), INST_USB_STORAGE_BULK,
             "protocol 50 is Bulk-Only");
    CHECK_EQ(inst_usb_storage(other, sizeof(other)), INST_USB_STORAGE_BULK,
             "other mass storage is not UAS");
    CHECK_EQ(inst_usb_storage(hid, sizeof(hid)), INST_USB_STORAGE_NONE,
             "other classes are not candidates");
    CHECK_EQ(inst_usb_storage(uas, 12), INST_USB_STORAGE_NONE,
             "the ID must fit in the reported bytes");
}

static void test_usb_binding(void)
{
    int verdict = inst_usb_binding(INST_USB_STORAGE_UAS, "XHCIUAS.SYS", 1);
    CHECK(verdict & INST_USB_STALE, "old xHCI98 binding is stale");
    CHECK(inst_usb_clear_binding(verdict, 1, 0), "absent stale binding is clearable");
    CHECK(!inst_usb_clear_binding(verdict, 0, 0), "a live binding stays");
    CHECK(!inst_usb_clear_binding(verdict, 1, 1), "Windows drive binding stays");
    CHECK(!inst_usb_clear_binding(verdict, 1, -1), "unknown Windows drive stays");
    CHECK_EQ(inst_usb_binding(INST_USB_STORAGE_NONE, "some.sys", 0), INST_USB_STALE,
             "a missing NTMPDriver marks a disconnected USB device stale");
    CHECK_EQ(inst_usb_binding(INST_USB_STORAGE_BULK, "vendor.sys", 1),
             INST_USB_OTHER_STORAGE, "working vendor storage is report only");
    CHECK_EQ(inst_usb_binding(INST_USB_STORAGE_BULK, "USBSTOR.SYS", 1), 0,
             "working USBSTOR stays");
    CHECK_EQ(inst_usb_binding(INST_USB_STORAGE_BULK, "rdcumsc.sys", 1), 0,
             "working RDC Bulk-Only storage stays");
}

static void test_uas_boot(void)
{
    CHECK(!inst_uas_boot_due(42, 1), "same boot or logoff leaves the check pending");
    CHECK(!inst_uas_boot_due(42, -1), "unread boot marker leaves the check pending");
    CHECK(!inst_uas_boot_due(0, 0), "no pending marker");
    CHECK(inst_uas_boot_due(42, 0), "run the check after restart");
    CHECK(inst_uas_ios_disk("RDCUUAS\\IosDisk\\0001"), "IOS disk child");
    CHECK(!inst_uas_ios_disk("RDCUUAS\\IosCdRom\\0001"), "CD children are not disks");
    CHECK_EQ(inst_uas_disk_letter("RDCUASIO", 1, "h", 1UL << 7), 'H',
             "child assignment agrees with a live drive");
    CHECK_EQ(inst_uas_disk_letter("rdcuasio", 1, "H", 1UL << 8), 0,
             "another unit's live drive does not count");
    CHECK_EQ(inst_uas_disk_letter("rdcuasio", 0, "H", 1UL << 7), 0,
             "a stopped disk's assignment does not count");
    CHECK_EQ(inst_uas_disk_letter("other", 1, "H", 1UL << 7), 0,
             "a child on a different port driver is reported");
}

static void test_uas_removal_rank(void)
{
    static const char *const units[] = {
        "RDCUUAS\\Disk&Ven_QEMU&Prod_QEMU_HARDDISK&Rev_2.5+\\X98UAS01&0",
        "rdcuuas\\IosDisk\\0001",
        "RDCUUAS\\IosCdRom\\0002"
    };
    static const char *const services[] = { "disk", "rdcuasio", "cdrom" };
    size_t i;

    for (i = 0; i < sizeof(units) / sizeof(units[0]); i++) {
        CHECK_EQ(inst_remove_rank_nt(units[i], services[i], 1), 0,
                 "NT removes a phantom UAS unit at rank zero");
        CHECK_EQ(inst_remove_rank_nt(units[i], services[i], 0), -1,
                 "NT leaves a live UAS unit to Plug and Play");
        CHECK_EQ(inst_remove_rank(units[i], services[i], 0), -1,
                 "9x leaves the unit to its dedicated removal path");
    }
    CHECK_EQ(inst_remove_rank_nt("USBSTOR\\Disk&Ven_QEMU\\0001", "disk", 1), -1,
             "NT leaves unrelated phantom disks alone");
    CHECK_EQ(inst_remove_rank_nt("USB\\VID_46F4&PID_0003\\X98UAS01", "rdcuas", 0), 0,
             "the UAS parent's rank stays the same");
}

static void test_storage_removal_rank_9x(void)
{
    CHECK_EQ(inst_remove_rank_9x("USB\\VID_46F4&PID_0001\\QI0002", "rdcumsc"), 0,
             "a USB storage device on rdcumsc goes before the hubs");
    CHECK_EQ(inst_remove_rank_9x("USB\\VID_46F4&PID_0001\\QI0001", "usbstor"), -1,
             "a USB storage device on another driver stays");
    CHECK_EQ(inst_remove_rank_9x("USB\\VID_0403&PID_6001\\A1", "rdcuser"), 1,
             "a serial adapter keeps its rank");
    CHECK_EQ(inst_remove_rank_9x("USB\\VID_46F4&PID_0003\\X98UAS01", "rdcuas"), 0,
             "a UAS device keeps its rank");
    CHECK_EQ(inst_remove_rank_9x("RDCUMS\\GENDISK\\0USB&VID_46F4&PID_0001&QI0002",
                                 "RDCUMSIO"), -1,
             "a storage unit has its own removal path");
    CHECK(inst_stor_unit_id("rdcums\\GENCDROM\\C0USB&VID_46F4&PID_0001&CD0001"),
          "a CD unit of rdcumsc.sys");
    CHECK(!inst_stor_unit_id("USBSTOR\\DISK&VEN_QEMU\\QI0001&0") &&
          !inst_stor_unit_id("RDCUUAS\\IosDisk\\0001") && !inst_stor_unit_id(NULL),
          "units of other drivers");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_uas_absent();
    test_uas_here();
    test_storage_removal_rank_9x();
    test_usb_storage();
    test_usb_binding();
    test_uas_boot();
    test_uas_removal_rank();
    test_di_nocopy();
    test_psw();
    test_settle_snapshot();
    test_settle_walk();
    test_settle_switch();
    printf("test_x98_inst: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
