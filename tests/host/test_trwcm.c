/*
 * test_trwcm.c - the USB Tree's device walk on Windows NT 3.1 to 4.0 and
 * Windows 95 (src/tree/rdcu_tr_wcm.c; design record 0065, section 4):
 * WDMHOST.SYS's tree text read, its depths, filters, held removals, a line
 * with no instance id, a cut answer and lines not read; WINWDM.386's
 * gateway records read, parents by id, a parent not hosted, a loop, a
 * short answer; the links, the handles across readings, each state's
 * status and problem, the driver keys in both forms with their hashes,
 * and the controller's compatible id.
 */

#include <stdio.h>
#include <string.h>
#include "../tree/rdcu_tr_wcm.h"
#include "test_harness.h"

static TR_WCM w;
static TR_WCM_SLOTS s;
static unsigned char rec[TR_WK_HDR_BYTES + 8 * TR_WK_NODE_BYTES];

static const char tree[] =
    "0 started rdcuehci PCI\\VEN_8086&DEV_24CD&SUBSYS_11001AF4&REV_10 [0] \\Device\\WdmPdo0\r\n"
    "  2 started rdcuehci USB\\RDCUEHCI_ROOT_HUB [1] \\Device\\RDCUEHCIRH0\r\n"
    "    4 started rdcuhid lower:filt upper:up2 (removal held) USB\\VID_0627&PID_0001 [5]\r\n"
    "    5 removed - USB\\VID_0781&PID_5567 [6]\r\n"
    "      6 started disk USB\\GONECHILD [1]\r\n"
    "    7 no-driver - USB\\VID_1234&PID_5678\r\n"
    "1 failed rdcuxhci PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01 [1]\r\n"
    "3 started rdcucm PCI\\VEN_8086&DEV_15EB&SUBSYS_00000000&REV_02 [2]\r\n";

static const char *key(int i, int k)
{
    static char kb[4][TR_WCM_KEY];
    static int next;
    char *b = kb[next++ & 3];

    tr_wcm_key(&w, i, k, b);
    return b;
}

static int find_dev(const char *devId)
{
    int i;

    for (i = 0; i < w.Count; i++) {
        if (strcmp(w.N[i].DevId, devId) == 0) {
            return i;
        }
    }
    return -1;
}

/* A PCI node, a child with a long device id, and its child. */
static void tr_sprintf_test(char *out, const char *longId)
{
    strcpy(out, "0 started rdcuehci PCI\\VEN_8086&DEV_24CD [0]\r\n  1 started x ");
    strcat(out, longId);
    strcat(out, " [5]\r\n    2 started y USB\\CHILD [7]\r\n");
}

static void test_hash(void)
{
    CHECK_EQ(tr_wcm_hash("A"), 0xC40BF6CCUL, "hash: rdc-winwdm's value of A");
    CHECK_EQ(tr_wcm_hash("pci#3"), tr_wcm_hash("PCI#3"), "hash: case folded");
    CHECK_EQ(tr_wcm_hash(NULL), 2166136261UL, "hash: none is the basis");
    CHECK_EQ(tr_wcm_hash("0"), 0x350CA8AFUL, "hash: 0");
}

static void test_tree(void)
{
    int pci;
    int rh;
    int hid;
    int nod;
    int x;
    int cm;
    int n;
    char out[32];
    unsigned long pr;

    n = tr_wcm_parse_tree(&w, tree, strlen(tree), 0);
    CHECK_EQ(n, 6, "tree: the nodes read, the removed one and its child left out");
    CHECK_EQ(w.Bad, 0, "tree: nothing bad");
    CHECK(strcmp(w.N[0].Id, TR_WCM_ROOT_ID) == 0, "tree: the root's id");
    pci = find_dev("PCI\\VEN_8086&DEV_24CD&SUBSYS_11001AF4&REV_10");
    rh = find_dev("USB\\RDCUEHCI_ROOT_HUB");
    hid = find_dev("USB\\VID_0627&PID_0001");
    nod = find_dev("USB\\VID_1234&PID_5678");
    x = find_dev("PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01");
    cm = find_dev("PCI\\VEN_8086&DEV_15EB&SUBSYS_00000000&REV_02");
    CHECK(pci > 0 && rh > 0 && hid > 0 && nod > 0 && x > 0 && cm > 0, "tree: every node found");
    CHECK_EQ(find_dev("USB\\VID_0781&PID_5567"), -1, "tree: removed left out");
    CHECK_EQ(find_dev("USB\\GONECHILD"), -1, "tree: a removed node's child left out");
    if (pci <= 0 || rh <= 0 || hid <= 0 || nod <= 0 || x <= 0 || cm <= 0) {
        return;
    }
    CHECK_EQ(w.N[0].Child, pci, "tree: the root's first child");
    CHECK_EQ(w.N[pci].Sibling, x, "tree: PCI siblings in order");
    CHECK_EQ(w.N[x].Sibling, cm, "tree: the third root");
    CHECK_EQ(w.N[cm].Sibling, -1, "tree: the last root");
    CHECK_EQ(w.N[rh].Parent, pci, "tree: depth 1 under depth 0");
    CHECK_EQ(w.N[hid].Parent, rh, "tree: depth 2 under depth 1");
    CHECK_EQ(w.N[hid].Sibling, nod, "tree: the removed sibling between is skipped");
    CHECK_EQ(w.N[hid].Number, 4UL, "tree: the host's number");
    CHECK(strcmp(w.N[hid].Service, "rdcuhid") == 0, "tree: the service past the filters");
    CHECK(strcmp(w.N[hid].Inst, "5") == 0, "tree: the instance after a held removal");
    CHECK(strcmp(w.N[nod].Service, "") == 0, "tree: - is no service");
    CHECK(strcmp(w.N[nod].Inst, "") == 0, "tree: no instance id");
    CHECK(strcmp(w.N[hid].Id, "USB\\VID_0627&PID_0001\\WDMHOST&4") == 0, "tree: the instance path");
    /* Status. */
    CHECK_EQ(tr_wcm_status(&w.N[hid], &pr), 0x0AUL, "status: started");
    CHECK_EQ(pr, 0UL, "status: started, no problem");
    CHECK_EQ(tr_wcm_status(&w.N[x], &pr), 0x400UL, "status: failed");
    CHECK_EQ(pr, 10UL, "status: failed start");
    CHECK_EQ(tr_wcm_status(&w.N[nod], &pr), 0x400UL, "status: no driver");
    CHECK_EQ(pr, 28UL, "status: failed install");
    CHECK_EQ(tr_wcm_status(&w.N[0], &pr), 0x0AUL, "status: the root started");
    /* Keys. */
    CHECK_EQ(w.N[pci].NHash, 1, "keys: a PCI node has one");
    CHECK(strcmp(key(pci, 0), "0") == 0, "keys: a PCI node's is its instance");
    CHECK_EQ(w.N[rh].NHash, 2, "keys: a child has two");
    CHECK(strcmp(key(rh, 0), "USB#RDCUEHCI_ROOT_HUB#1") == 0, "keys: unique form");
    CHECK(strcmp(key(rh, 1), "USB#RDCUEHCI_ROOT_HUB#350CA8AF&1") == 0, "keys: parent's hash form");
    CHECK_EQ(w.N[hid].NHash, 3, "keys: a grandchild has three");
    CHECK(strcmp(key(hid, 1), "USB#VID_0627&PID_0001#3AF5074A&5") == 0, "keys: over the parent's unique key");
    CHECK(strcmp(key(hid, 2), "USB#VID_0627&PID_0001#A02F0CF5&5") == 0, "keys: over the parent's hashed key");
    CHECK(tr_wcm_key_is(&w, hid, "usb#vid_0627&pid_0001#a02f0cf5&5"), "keys: matched without case");
    CHECK(tr_wcm_key_is(&w, rh, "USB#RDCUEHCI_ROOT_HUB#1"), "keys: unique matched");
    CHECK(!tr_wcm_key_is(&w, rh, "USB#RDCUEHCI_ROOT_HUB#350CA8AF&2"), "keys: another instance not");
    CHECK(!tr_wcm_key_is(&w, hid, ""), "keys: empty never");
    CHECK(strcmp(key(nod, 0), "USB#VID_1234&PID_5678#") == 0, "keys: no instance id");
    /* Compatible ids. */
    CHECK_EQ(tr_wcm_compat(&w, pci, out, sizeof(out)), 13U, "compat: rdcuehci's PCI node");
    CHECK(memcmp(out, "PCI\\CC_0C03\0\0", 13) == 0, "compat: the class id, two NULs");
    CHECK_EQ(tr_wcm_compat(&w, x, out, sizeof(out)), 13U, "compat: rdcuxhci's PCI node");
    CHECK_EQ(tr_wcm_compat(&w, cm, out, sizeof(out)), 0U, "compat: rdcucm's not");
    CHECK_EQ(tr_wcm_compat(&w, rh, out, sizeof(out)), 0U, "compat: a USB node not");
    CHECK_EQ(tr_wcm_compat(&w, pci, out, 12), 0U, "compat: no room");
    CHECK_EQ(tr_wcm_find(&w, "usb\\vid_0627&pid_0001\\wdmhost&4"), hid, "find: without case");
    CHECK_EQ(tr_wcm_find(&w, "USB\\NONE"), -1, "find: absent");
}

static void test_tree_bad(void)
{
    static const char bad[] =
        "0 started rdcuehci PCI\\A [0]\n"
        "    9 started x USB\\TOO_DEEP [1]\n"
        " 3 started x USB\\ODD_INDENT\n"
        "x started y USB\\NOT_A_NUMBER\n"
        "4 running y USB\\NO_STATE\n"
        "5 started y\n"
        "6 started y (removal USB\\BROKEN_HELD\n"
        "7 started y USB\\BRACKET [open\n"
        "\n"
        "  8 started rdcuehci USB\\OK [2]\n"
        "  10 started rdcuehci USB\\CUT_HE";
    int n;

    n = tr_wcm_parse_tree(&w, bad, strlen(bad), 0);
    CHECK_EQ(n, 3, "bad: the good lines read");
    CHECK_EQ(w.Bad, 7, "bad: each malformed line counted");
    CHECK(find_dev("USB\\OK") > 0 && w.N[find_dev("USB\\OK")].Parent == find_dev("PCI\\A"),
          "bad: a good line after bad ones under its parent");
    n = tr_wcm_parse_tree(&w, bad, strlen(bad), 1);
    CHECK_EQ(n, 2, "cut: the last line not read");
    CHECK_EQ(w.Bad, 8, "cut: counted as not whole");
    CHECK_EQ(find_dev("USB\\CUT_HE"), -1, "cut: the cut line left out");
    n = tr_wcm_parse_tree(&w, "0 started rdcuehci PCI\\NOINST\r\n", 31, 0);
    CHECK_EQ(n, 1, "no instance: read");
    CHECK(w.Count == 2 && strcmp(key(1, 0), "") == 0, "no instance: an empty key");
    CHECK(!tr_wcm_key_is(&w, 1, ""), "no instance: an empty key never matches");
    n = tr_wcm_parse_tree(&w, "", 0, 0);
    CHECK_EQ(n, 0, "empty: nothing");
    CHECK_EQ(w.Count, 1, "empty: the root alone");
    CHECK_EQ(w.N[0].Child, -1, "empty: the root has no child");
}

static void put32(unsigned char *b, unsigned long v)
{
    b[0] = (unsigned char)(v & 0xFF);
    b[1] = (unsigned char)((v >> 8) & 0xFF);
    b[2] = (unsigned char)((v >> 16) & 0xFF);
    b[3] = (unsigned char)((v >> 24) & 0xFF);
}

static void put_node(int k, unsigned long st, unsigned long fl, const char *id, const char *parent)
{
    unsigned char *r = rec + TR_WK_HDR_BYTES + (size_t)k * TR_WK_NODE_BYTES;

    memset(r, 0, TR_WK_NODE_BYTES);
    put32(r, st);
    put32(r + 4, fl);
    strcpy((char *)r + 8, id);
    strcpy((char *)r + 8 + TR_WCM_ID, parent);
}

static void test_nodes(void)
{
    int c;
    int rh;
    int dev;
    int orph;
    int n;
    unsigned long pr;

    memset(rec, 0, sizeof(rec));
    put32(rec, 6UL);
    put32(rec + 4, (unsigned long)sizeof(rec));
    /* A child listed before its parent. */
    put_node(0, 1UL, 1UL, "USB\\VID_0781&PID_5567\\1234", "USB\\RDCUEHCI_ROOT_HUB\\0000");
    put_node(1, 1UL, 0UL, "PCI\\VEN_8086&DEV_24CD&SUBSYS_11001AF4&REV_10\\000038", "");
    put_node(2, 1UL, 0UL, "USB\\RDCUEHCI_ROOT_HUB\\0000", "PCI\\VEN_8086&DEV_24CD&SUBSYS_11001AF4&REV_10\\000038");
    put_node(3, 3UL, 0UL, "USB\\ORPHAN\\0001", "USB\\NOT_HOSTED\\0001");
    put_node(4, 0UL, 0UL, "USB\\LOOP_A\\1", "USB\\LOOP_B\\1");
    put_node(5, 2UL, 0UL, "USB\\LOOP_B\\1", "USB\\LOOP_A\\1");
    n = tr_wcm_parse_nodes(&w, rec, sizeof(rec));
    CHECK_EQ(n, 6, "nodes: every record read");
    CHECK_EQ(w.Bad, 0, "nodes: nothing bad");
    dev = tr_wcm_find(&w, "USB\\VID_0781&PID_5567\\1234");
    c = tr_wcm_find(&w, "PCI\\VEN_8086&DEV_24CD&SUBSYS_11001AF4&REV_10\\000038");
    rh = tr_wcm_find(&w, "USB\\RDCUEHCI_ROOT_HUB\\0000");
    orph = tr_wcm_find(&w, "USB\\ORPHAN\\0001");
    CHECK(dev > 0 && c > 0 && rh > 0 && orph > 0, "nodes: each found by its id");
    if (dev <= 0 || c <= 0 || rh <= 0 || orph <= 0) {
        return;
    }
    CHECK_EQ(w.N[dev].Parent, rh, "nodes: a child listed first under its parent");
    CHECK_EQ(w.N[rh].Parent, c, "nodes: the root hub under its controller");
    CHECK_EQ(w.N[c].Parent, 0, "nodes: no parent id: under the root");
    CHECK_EQ(w.N[orph].Parent, 0, "nodes: a parent not hosted: under the root");
    CHECK(w.N[tr_wcm_find(&w, "USB\\LOOP_A\\1")].Parent == 0 ||
          w.N[tr_wcm_find(&w, "USB\\LOOP_B\\1")].Parent == 0, "nodes: a loop cut at the root");
    CHECK_EQ(tr_wcm_status(&w.N[dev], &pr), 0x400AUL, "nodes: started and removable");
    CHECK_EQ(tr_wcm_status(&w.N[orph], &pr), 0x400UL, "nodes: failed");
    CHECK_EQ(pr, 10UL, "nodes: failed start");
    CHECK_EQ(tr_wcm_status(&w.N[tr_wcm_find(&w, "USB\\LOOP_A\\1")], &pr), 0UL, "nodes: not started");
    CHECK_EQ(w.N[dev].NHash, 0, "nodes: no driver keys on Windows 95");
    CHECK_EQ(tr_wcm_compat(&w, c, (char *)rec, 32), 0U, "nodes: no compatible id on Windows 95");
    /* Short and wrong answers. */
    CHECK_EQ(tr_wcm_parse_nodes(&w, rec, 7), -1, "nodes: no header");
    put32(rec, 8UL);
    CHECK_EQ(tr_wcm_parse_nodes(&w, rec, sizeof(rec) - 1), -1, "nodes: count past the answer");
    put32(rec, 2UL);
    memset(rec + TR_WK_HDR_BYTES + 8, 'x', TR_WCM_ID);
    CHECK_EQ(tr_wcm_parse_nodes(&w, rec, sizeof(rec)), 1, "nodes: an id with no NUL not read");
    CHECK_EQ(w.Bad, 1, "nodes: counted");
    put_node(0, 9UL, 0UL, "USB\\X\\1", "");
    CHECK_EQ(tr_wcm_parse_nodes(&w, rec, sizeof(rec)), 1, "nodes: a state not known not read");
    put_node(0, 1UL, 0UL, "", "");
    CHECK_EQ(tr_wcm_parse_nodes(&w, rec, sizeof(rec)), 1, "nodes: an empty id not read");
}

static void test_slots(void)
{
    int hid;
    unsigned long h;
    static const char again[] =
        "0 started rdcuehci PCI\\VEN_8086&DEV_24CD&SUBSYS_11001AF4&REV_10 [0]\r\n"
        "1 started rdcuxhci PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01 [1]\r\n"
        "  2 started rdcuehci USB\\RDCUEHCI_ROOT_HUB [1]\r\n"
        "    4 started rdcuhid USB\\VID_0627&PID_0001 [5]\r\n";

    memset(&s, 0, sizeof(s));
    tr_wcm_parse_tree(&w, tree, strlen(tree), 0);
    tr_wcm_slots(&w, &s);
    hid = find_dev("USB\\VID_0627&PID_0001");
    h = (unsigned long)w.N[hid].Slot + 1UL;
    CHECK_EQ(tr_wcm_index(&w, &s, h), hid, "slots: a handle names its node");
    CHECK_EQ(tr_wcm_index(&w, &s, 1UL), 0, "slots: the root is handle 1");
    CHECK_EQ(tr_wcm_index(&w, &s, 0UL), -1, "slots: 0 names nothing");
    CHECK_EQ(tr_wcm_index(&w, &s, 999UL), -1, "slots: past the slots nothing");
    tr_wcm_parse_tree(&w, again, strlen(again), 0);
    tr_wcm_slots(&w, &s);
    hid = find_dev("USB\\VID_0627&PID_0001");
    CHECK_EQ(tr_wcm_index(&w, &s, h), hid, "slots: the same handle after another reading");
    CHECK_EQ(w.N[hid].Parent, find_dev("USB\\RDCUEHCI_ROOT_HUB"), "slots: the new reading's parent");
    {
        int k;
        int gone = -1;
        for (k = 0; k < s.Count; k++) {
            if (strcmp(s.Id[k], "USB\\VID_1234&PID_5678\\WDMHOST&7") == 0) {
                gone = k;
            }
        }
        CHECK(gone >= 0, "slots: a node gone keeps its slot");
        CHECK_EQ(tr_wcm_index(&w, &s, (unsigned long)gone + 1UL), -1, "slots: and names nothing now");
    }
    /* Full: the ids known keep their handles, a new one gets none and the
     * reading is not whole; no handle ever names another device. */
    {
        int k;
        int gone = -1;
        for (k = 0; k < s.Count; k++) {
            if (strcmp(s.Id[k], "USB\\VID_1234&PID_5678\\WDMHOST&7") == 0) {
                gone = k;
            }
        }
        for (k = s.Count; k < TR_WCM_NSLOTS; k++) {
            sprintf(s.Id[k], "FILL\\%d", k);
        }
        s.Count = TR_WCM_NSLOTS;
        tr_wcm_parse_tree(&w, tree, strlen(tree), 0);
        tr_wcm_slots(&w, &s);
        hid = find_dev("USB\\VID_0627&PID_0001");
        CHECK_EQ(tr_wcm_index(&w, &s, h), hid, "slots: full: a known id keeps its handle");
        CHECK(gone >= 0 && tr_wcm_index(&w, &s, (unsigned long)gone + 1UL) == find_dev("USB\\VID_1234&PID_5678"),
              "slots: full: a device back keeps its own handle");
        CHECK_EQ(s.Count, TR_WCM_NSLOTS, "slots: full: none added");
        CHECK_EQ(w.Bad, 0, "slots: full: every id known, nothing lost");
        tr_wcm_parse_tree(&w, "0 started x PCI\\NEW [9]\r\n", 25, 0);
        tr_wcm_slots(&w, &s);
        CHECK_EQ(w.N[1].Slot, -1, "slots: full: a new id gets no handle");
        CHECK_EQ(w.Bad, 1, "slots: full: the reading not whole");
        CHECK_EQ(tr_wcm_index(&w, &s, h), -1, "slots: full: an old handle names nothing new");
    }
}

/* Two identical devices share a device id and an instance id under two
 * hubs; their instance paths and handles stay apart. A key cut at 159
 * characters, and its child's hash taken over the cut key, as the host's
 * bounded appends make them. */
static void test_twins_and_cut(void)
{
    char text[1024];
    char longId[200];
    char want[TR_WCM_KEY];
    int a;
    int b;
    int i;
    int c;
    int g;
    unsigned long h;
    int d;

    strcpy(text,
           "0 started rdcuehci PCI\\VEN_8086&DEV_24CD&SUBSYS_11001AF4&REV_10 [0]\r\n"
           "  1 started rdcuehci USB\\RDCUEHCI_HUB [1]\r\n"
           "    2 started rdcuhid USB\\VID_0627&PID_0001 [1]\r\n"
           "  3 started rdcuehci USB\\RDCUEHCI_HUB [2]\r\n"
           "    4 started rdcuhid USB\\VID_0627&PID_0001 [1]\r\n");
    memset(&s, 0, sizeof(s));
    CHECK_EQ(tr_wcm_parse_tree(&w, text, strlen(text), 0), 5, "twins: read");
    tr_wcm_slots(&w, &s);
    a = tr_wcm_find(&w, "USB\\VID_0627&PID_0001\\WDMHOST&2");
    b = tr_wcm_find(&w, "USB\\VID_0627&PID_0001\\WDMHOST&4");
    CHECK(a > 0 && b > 0 && a != b, "twins: two instance paths");
    if (a > 0 && b > 0) {
        CHECK(strcmp(w.N[a].DevId, w.N[b].DevId) == 0, "twins: one raw device id");
        CHECK(w.N[a].Slot != w.N[b].Slot, "twins: two handles");
        CHECK(strcmp(key(a, 0), key(b, 0)) == 0, "twins: the same unique form");
        CHECK(strcmp(key(a, 1), key(b, 1)) != 0, "twins: the parent's hash tells them apart");
        CHECK(!tr_wcm_key_is(&w, a, key(b, 1)), "twins: one's hashed key not the other's");
        CHECK_EQ(tr_wcm_key_owner(&w, key(a, 0)), -1, "twins: a form both have names neither");
        CHECK_EQ(tr_wcm_key_owner(&w, key(a, 1)), a, "twins: a form one has names it");
        CHECK_EQ(tr_wcm_key_owner(&w, "USB#NONE#1"), -1, "owner: none");
    }
    /* A device id of 158 characters: its key is cut at 159. */
    memset(longId, 'Q', 158);
    memcpy(longId, "USB\\", 4);
    longId[158] = '\0';
    tr_sprintf_test(text, longId);
    CHECK_EQ(tr_wcm_parse_tree(&w, text, strlen(text), 0), 3, "cut key: read");
    c = find_dev(longId);
    CHECK(c > 0, "cut key: found");
    if (c <= 0) {
        return;
    }
    CHECK_EQ(strlen(key(c, 0)), 159U, "cut key: 159 characters");
    CHECK(key(c, 0)[3] == '#' && key(c, 0)[158] == '#', "cut key: the instance left off");
    g = w.N[c].Child;
    CHECK(g > 0, "cut key: its child");
    if (g <= 0) {
        return;
    }
    /* The child's hashed form over the parent's cut key. */
    strcpy(want, "USB#CHILD#");
    h = tr_wcm_hash(key(c, 0));
    i = (int)strlen(want);
    for (d = 7; d >= 0; d--) {
        want[i + d] = "0123456789ABCDEF"[h & 15UL];
        h >>= 4;
    }
    want[i + 8] = '&';
    strcpy(want + i + 9, "7");
    CHECK(tr_wcm_key_is(&w, g, want), "cut key: the child's hash over the cut key");
    /* A device id of 157 characters: its instance cut to one of two. */
    longId[157] = '\0';
    tr_sprintf_test(text, longId);
    {
        char *q = strstr(text, " [5]");
        if (q != NULL) {
            memmove(q + 5, q + 4, strlen(q + 4) + 1);
            memcpy(q, " [56]", 5);
        }
    }
    CHECK_EQ(tr_wcm_parse_tree(&w, text, strlen(text), 0), 3, "cut inst: read");
    c = find_dev(longId);
    CHECK(c > 0 && strlen(key(c, 0)) == 159U && key(c, 0)[158] == '5',
          "cut inst: the key holds 159 characters, the instance's first");
    CHECK(tr_wcm_hash("usb#a") == tr_wcm_hash("USB#A"), "hash: mixed case folded");
    CHECK(tr_wcm_hash("usb#a") != tr_wcm_hash("usb#b"), "hash: differs");
}

/* A chain of 20 nodes below a PCI node, each with an instance id unique
 * only among its siblings: the deepest one's key hashed over its parent's
 * last form is among its forms, and each node has one form more than its
 * parent. */
static void test_deep(void)
{
    static char text[4096];
    char line[80];
    char want[TR_WCM_KEY];
    int d;
    int j;
    int last;
    int ok = 1;

    strcpy(text, "0 started rdcuehci PCI\\VEN_8086&DEV_24CD [0]\r\n");
    for (d = 1; d <= 20; d++) {
        for (j = 0; j < d; j++) {
            strcat(text, "  ");
        }
        sprintf(line, "%d started rdcuhub USB\\HUB%d [1]\r\n", d, d);
        strcat(text, line);
    }
    CHECK_EQ(tr_wcm_parse_tree(&w, text, strlen(text), 0), 21, "deep: read");
    last = find_dev("USB\\HUB20");
    for (d = 2; d <= 21; d++) {
        if (w.N[d].NHash != w.N[w.N[d].Parent].NHash + 1) {
            ok = 0;
        }
    }
    CHECK(ok, "deep: one form more than the parent at every depth");
    CHECK_EQ(w.N[last].NHash, 21, "deep: 21 forms at depth 20");
    tr_wcm_key(&w, last, 20, want);
    CHECK(tr_wcm_key_is(&w, last, want), "deep: the form over the parent's last");
    CHECK_EQ(tr_wcm_key_owner(&w, want), last, "deep: it names the node");
    CHECK(!tr_wcm_key(&w, last, 21, want), "deep: no form past the last");
}

/* rdc-winwdm's design record 0034: class:, guid: and caps: after the PDO
 * name, an unknown key passed over, a caps: not of eight hexadecimal
 * digits not taken; Windows 95's capabilities in a record's flags. */
static void test_fields(void)
{
    static const char text[] =
        "0 started rdcuehci PCI\\VEN_8086&DEV_24CD [0] \\Device\\WdmPdo0 class:USB guid:{36FC9E60-C465-11CF-8056-444553540000} caps:00000004 later:x\r\n"
        "  1 started disk USB\\DISK [1] class:DiskDrive caps:000000080\r\n"
        "  2 started disk USB\\DISK2 [2] caps:0000000G new:1\r\n"
        "  3 started x USB\\BARE\r\n";
    unsigned char r[TR_WK_HDR_BYTES + TR_WK_NODE_BYTES];
    int a;
    int b;
    int c;
    int d;

    CHECK_EQ(tr_wcm_parse_tree(&w, text, strlen(text), 0), 4, "fields: read");
    CHECK_EQ(w.Bad, 0, "fields: nothing bad");
    a = find_dev("PCI\\VEN_8086&DEV_24CD");
    b = find_dev("USB\\DISK");
    c = find_dev("USB\\DISK2");
    d = find_dev("USB\\BARE");
    CHECK(a > 0 && b > 0 && c > 0 && d > 0, "fields: found");
    if (a <= 0 || b <= 0 || c <= 0 || d <= 0) {
        return;
    }
    CHECK(strcmp(w.N[a].Class, "USB") == 0, "fields: class after the PDO name");
    CHECK(strcmp(w.N[a].Guid, "{36FC9E60-C465-11CF-8056-444553540000}") == 0, "fields: guid");
    CHECK(w.N[a].HasCaps && w.N[a].Caps == 4UL, "fields: caps");
    CHECK(strcmp(w.N[a].Inst, "0") == 0, "fields: the instance before them");
    CHECK(strcmp(w.N[b].Class, "DiskDrive") == 0, "fields: class with no PDO name");
    CHECK(!w.N[b].HasCaps, "fields: caps of nine digits not taken");
    CHECK(!w.N[c].HasCaps && w.N[c].Class[0] == '\0', "fields: caps not hexadecimal not taken");
    CHECK(!w.N[d].HasCaps && w.N[d].Class[0] == '\0' && w.N[d].Guid[0] == '\0', "fields: none");
    memset(r, 0, sizeof(r));
    put32(r, 1UL);
    put32(r + TR_WK_HDR_BYTES, 1UL);
    put32(r + TR_WK_HDR_BYTES + 4, 0x2UL | (0x84UL << 8));
    strcpy((char *)r + TR_WK_HDR_BYTES + 8, "USB\\VID_0781&PID_5567\\1234");
    CHECK_EQ(tr_wcm_parse_nodes(&w, r, sizeof(r)), 1, "fields: a record read");
    CHECK(w.N[1].HasCaps && w.N[1].Caps == 0x84UL && !w.N[1].Removable, "fields: Windows 95's capabilities");
    put32(r + TR_WK_HDR_BYTES + 4, 0x1UL | (0x84UL << 8));
    tr_wcm_parse_nodes(&w, r, sizeof(r));
    CHECK(!w.N[1].HasCaps && w.N[1].Removable, "fields: no capabilities without bit 1");
}

static void test_open_cr(void)
{
    CHECK_EQ(tr_wcm_open_cr(5UL), 0x33UL, "removal: WDMHOST not opened for write, access denied: CR_ACCESS_DENIED");
    CHECK_EQ(tr_wcm_open_cr(2UL), 0x13UL, "removal: WDMHOST not there: CR_FAILURE");
    CHECK_EQ(tr_wcm_open_cr(0UL), 0x13UL, "removal: no error code: CR_FAILURE");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_hash();
    test_tree();
    test_tree_bad();
    test_twins_and_cut();
    test_deep();
    test_fields();
    test_nodes();
    test_slots();
    test_open_cr();

    printf("\n%d checks, %d failures\n", checks, failures);
    return failures;
    }
}
