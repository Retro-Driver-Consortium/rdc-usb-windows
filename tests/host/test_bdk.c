/* test_bdk.c - the Windows disk's place on 98 SE and ME
 * for the boot converter (src/installer/rdcu_inst_bdk.c; design record
 * 0002, section 6.12, Q45): absent (0), on the path (1) and unread (-1) on
 * fixtures of a 98 SE device tree, the disk on an IDE channel, on a USB
 * stick behind xHCI98's controller and behind another, and every way the
 * reading is not made. This project's own suite.
 *
 * A fixture is a list of nodes, each with its parent, its drive letters
 * (or none) and whether it is started; a read can be made unreadable. */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_bdk.h"

typedef struct FN {
    const char *Id;
    const char *Parent;     /* NULL at the root                     */
    const char *Letters;    /* NULL: no value                       */
    int Started;            /* 1, 0, or BDK_UNREADABLE              */
} FN;

typedef struct FIX {
    const FN *Nodes;
    int NodeUnread;         /* the n-th Node read fails (1-based)   */
    const char *LettersUnread;
    const char *ParentUnread;
    unsigned long Extra;    /* nodes added beyond the list          */
} FIX;

static FIX fix;

static const FN *find(const char *id)
{
    const FN *n;

    for (n = fix.Nodes; n->Id != NULL; n++) {
        if (strcmp(n->Id, id) == 0) {
            return n;
        }
    }
    return NULL;
}

static int f_node(void *ctx, unsigned long index, char *id, size_t cap)
{
    unsigned long n = 0;

    (void)ctx;
    if (fix.NodeUnread != 0 && index + 1 == (unsigned long)fix.NodeUnread) {
        return BDK_UNREADABLE;
    }
    while (fix.Nodes[n].Id != NULL) {
        n++;
    }
    if (index < n) {
        strncpy(id, fix.Nodes[index].Id, cap - 1);
        id[cap - 1] = '\0';
        return BDK_PRESENT;
    }
    if (index < n + fix.Extra) {
        sprintf(id, "ROOT\\EXTRA\\%04lu", index);
        return BDK_PRESENT;
    }
    return BDK_ABSENT;
}

static int f_letters(void *ctx, const char *id, char *buf, size_t cap)
{
    const FN *n = find(id);

    (void)ctx;
    if (fix.LettersUnread != NULL && strcmp(fix.LettersUnread, id) == 0) {
        return BDK_UNREADABLE;
    }
    if (n == NULL || n->Letters == NULL) {
        return BDK_ABSENT;
    }
    if (strlen(n->Letters) + 1 > cap) {
        return BDK_UNREADABLE;
    }
    strcpy(buf, n->Letters);
    return BDK_PRESENT;
}

static int f_parent(void *ctx, const char *id, char *buf, size_t cap)
{
    const FN *n = find(id);

    (void)ctx;
    if (fix.ParentUnread != NULL && strcmp(fix.ParentUnread, id) == 0) {
        return BDK_UNREADABLE;
    }
    if (n == NULL) {
        return BDK_UNREADABLE;
    }
    if (n->Parent == NULL) {
        return BDK_ABSENT;
    }
    strncpy(buf, n->Parent, cap - 1);
    buf[cap - 1] = '\0';
    return BDK_PRESENT;
}

static int f_started(void *ctx, const char *id)
{
    const FN *n = find(id);

    (void)ctx;
    return n == NULL ? BDK_UNREADABLE : n->Started;
}

static BDK_PATH path;

static void run(const FN *nodes, char letter)
{
    BDK_IO io;

    memset(&io, 0, sizeof(io));
    fix.Nodes = nodes;
    io.Letter = letter;
    io.Node = f_node;
    io.Letters = f_letters;
    io.Parent = f_parent;
    io.Started = f_started;
    inst_bdk_read(&io, &path);
}

#define ROOT    "HTREE\\ROOT\\0"
#define PCIBUS  "ROOT\\*PNP0A03\\0000"
#define IDE     "PCI\\VEN_8086&DEV_7111&SUBSYS_00000000&REV_01\\BUS_00&DEV_01&FUNC_01"
#define XHCI    "PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\\BUS_00&DEV_04&FUNC_00"
#define EHCI    "PCI\\VEN_8086&DEV_24CD&SUBSYS_11001AF4&REV_10\\BUS_00&DEV_05&FUNC_00"
#define RHX     "USB\\XHCI98_ROOT_HUB\\0"
#define RHE     "USB\\ROOT_HUB20\\0"

/* The Windows disk on the IDE channel; a USB stick behind xHCI98's
 * controller holding D. */
static const FN ideTree[] = {
    { ROOT, NULL, NULL, 1 },
    { PCIBUS, ROOT, NULL, 1 },
    { IDE, PCIBUS, NULL, 1 },
    { "ESDI\\GENERIC_IDE__DISK_TYPE47_\\MF&CHILD0000&PCI&VEN_8086&DEV_7111", IDE, "C", 1 },
    { XHCI, PCIBUS, NULL, 1 },
    { RHX, XHCI, NULL, 1 },
    { "USB\\VID_0781&PID_5567\\4C530001", RHX, NULL, 1 },
    { "SCSI\\SANDISK_CRUZER_BLADE\\4C530001", "USB\\VID_0781&PID_5567\\4C530001", "D", 1 },
    { EHCI, PCIBUS, NULL, 1 },
    { NULL, NULL, NULL, 0 }
};

/* Windows on a USB stick behind xHCI98's controller (an F6 install). */
static const FN usbTree[] = {
    { ROOT, NULL, NULL, 1 },
    { PCIBUS, ROOT, NULL, 1 },
    { IDE, PCIBUS, NULL, 1 },
    { XHCI, PCIBUS, NULL, 1 },
    { RHX, XHCI, NULL, 1 },
    { "USB\\VID_0781&PID_5567\\4C530001", RHX, NULL, 1 },
    { "SCSI\\SANDISK_CRUZER_BLADE\\4C530001", "USB\\VID_0781&PID_5567\\4C530001", "CE", 1 },
    { EHCI, PCIBUS, NULL, 1 },
    { RHE, EHCI, NULL, 1 },
    { NULL, NULL, NULL, 0 }
};

/* Windows behind the EHCI controller, under NUSB. */
static const FN ehciTree[] = {
    { ROOT, NULL, NULL, 1 },
    { PCIBUS, ROOT, NULL, 1 },
    { XHCI, PCIBUS, NULL, 1 },
    { EHCI, PCIBUS, NULL, 1 },
    { RHE, EHCI, NULL, 1 },
    { "USB\\VID_0951&PID_1666\\0001", RHE, NULL, 1 },
    { "USBSTOR\\DISK&VEN_KINGSTON&PROD_DT\\0001", "USB\\VID_0951&PID_1666\\0001", "c", 1 },
    { NULL, NULL, NULL, 0 }
};

/* No node holds the letter (MS-DOS compatibility mode). */
static const FN compatTree[] = {
    { ROOT, NULL, NULL, 1 },
    { PCIBUS, ROOT, NULL, 1 },
    { IDE, PCIBUS, NULL, 1 },
    { XHCI, PCIBUS, NULL, 1 },
    { "SCSI\\SANDISK_CRUZER_BLADE\\4C530001", XHCI, "D", 1 },
    { NULL, NULL, NULL, 0 }
};

/* Two nodes hold the letter. */
static const FN twoTree[] = {
    { ROOT, NULL, NULL, 1 },
    { PCIBUS, ROOT, NULL, 1 },
    { IDE, PCIBUS, NULL, 1 },
    { "ESDI\\GENERIC_IDE__DISK_TYPE47_\\A", IDE, "C", 1 },
    { XHCI, PCIBUS, NULL, 1 },
    { "SCSI\\SANDISK_CRUZER_BLADE\\4C530001", XHCI, "CD", 1 },
    { NULL, NULL, NULL, 0 }
};

/* The disk holding the letter not started. */
static const FN stoppedTree[] = {
    { ROOT, NULL, NULL, 1 },
    { PCIBUS, ROOT, NULL, 1 },
    { IDE, PCIBUS, NULL, 1 },
    { "ESDI\\GENERIC_IDE__DISK_TYPE47_\\A", IDE, "C", 0 },
    { NULL, NULL, NULL, 0 }
};

static const FN statusTree[] = {
    { ROOT, NULL, NULL, 1 },
    { "ESDI\\GENERIC_IDE__DISK_TYPE47_\\A", ROOT, "C", BDK_UNREADABLE },
    { NULL, NULL, NULL, 0 }
};

/* A chain longer than the bound. */
static FN deepTree[BDK_DEPTH + 4];
static char deepIds[BDK_DEPTH + 3][32];

int main(void)
{
    RdcuHostNoDialogs();
    {
    unsigned i;

    /* The Windows disk on IDE: xHCI98's controller is not on its chain. */
    run(ideTree, 'C');
    CHECK(path.State == 1 && path.Count == 4, "IDE: the chain read, disk to root");
    CHECK(inst_bdk_has(&path, XHCI) == 0, "IDE: the xHCI controller: 0, go on");
    CHECK(inst_bdk_has(&path, EHCI) == 0, "IDE: the EHCI controller: 0");
    CHECK(inst_bdk_has(&path, IDE) == 1, "IDE: its own channel: 1");
    CHECK(inst_bdk_has(&path, "pci\\ven_8086&dev_7111&subsys_00000000&rev_01\\bus_00&dev_01&func_01") == 1,
          "ids compared without regard to case");

    /* Windows on a USB stick behind xHCI98's controller: stop. */
    run(usbTree, 'C');
    CHECK(path.State == 1 && inst_bdk_has(&path, XHCI) == 1,
          "USB: the controller behind the Windows disk: 1, stop");
    CHECK(inst_bdk_has(&path, RHX) == 1, "USB: its root hub on the chain");
    CHECK(inst_bdk_has(&path, EHCI) == 0, "USB: the other controller: 0");
    run(usbTree, 'e');
    CHECK(path.State == 1 && inst_bdk_has(&path, XHCI) == 1,
          "the letter in lower case, the second of two letters");

    /* Behind another controller: go on for xHCI98's. */
    run(ehciTree, 'C');
    CHECK(path.State == 1 && inst_bdk_has(&path, XHCI) == 0 &&
          inst_bdk_has(&path, EHCI) == 1,
          "the disk behind the EHCI controller: 0 for the xHCI one");

    /* Not read: each stops. */
    run(compatTree, 'C');
    CHECK(path.State == -1 && inst_bdk_has(&path, XHCI) == -1 &&
          inst_bdk_has(&path, IDE) == -1,
          "no node holds the drive (compatibility mode): -1 for every controller");
    run(twoTree, 'C');
    CHECK(path.State == -1 && inst_bdk_has(&path, XHCI) == -1,
          "two nodes hold the drive: -1");
    run(stoppedTree, 'C');
    CHECK(path.State == -1, "the disk not started: -1");
    run(statusTree, 'C');
    CHECK(path.State == -1, "the disk's status not read: -1");
    run(ideTree, 0);
    CHECK(path.State == -1, "no drive letter (a UNC Windows folder): -1");
    run(ideTree, '1');
    CHECK(path.State == -1, "not a letter: -1");
    fix.NodeUnread = 3;
    run(ideTree, 'C');
    CHECK(path.State == -1, "the tree not read whole: -1");
    fix.NodeUnread = 0;
    fix.LettersUnread = XHCI;
    run(ideTree, 'C');
    CHECK(path.State == -1, "an assignment not read, even of another node: -1");
    fix.LettersUnread = NULL;
    fix.ParentUnread = IDE;
    run(ideTree, 'C');
    CHECK(path.State == -1 && inst_bdk_has(&path, IDE) == -1,
          "a parent on the chain not read: -1");
    fix.ParentUnread = NULL;
    fix.Extra = BDK_NODES_MAX;
    run(ideTree, 'C');
    CHECK(path.State == -1, "a tree larger than the bound: -1");
    fix.Extra = 0;

    /* A chain longer than the bound. */
    for (i = 0; i < BDK_DEPTH + 3; i++) {
        sprintf(deepIds[i], "ROOT\\DEEP\\%04u", i);
        deepTree[i].Id = deepIds[i];
        deepTree[i].Parent = i == 0 ? NULL : deepIds[i - 1];
        deepTree[i].Letters = i == BDK_DEPTH + 2 ? "C" : NULL;
        deepTree[i].Started = 1;
    }
    deepTree[BDK_DEPTH + 3].Id = NULL;
    run(deepTree, 'C');
    CHECK(path.State == -1, "a chain deeper than the bound: -1");
    deepTree[BDK_DEPTH + 2].Letters = NULL;
    deepTree[BDK_DEPTH - 1].Letters = "C";
    run(deepTree, 'C');
    CHECK(path.State == 1 && path.Count == BDK_DEPTH, "a chain at the bound: read");

    printf("test_bdk: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
