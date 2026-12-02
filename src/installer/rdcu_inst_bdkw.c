/* rdcu_inst_bdkw.c - the 98 SE and ME boot converter's system reader for
 * rdcu_inst_bdk.c, through BDK_IO (design record 0002, section 6.12, Q45).
 *
 * The tree is the configuration manager's (CFGMGR32.DLL, loaded from the
 * system directory, its routines looked up at run time as the engine looks
 * them up): every present device node from the root, by CM_Get_Child and
 * CM_Get_Sibling, each by its instance id (CM_Get_Device_IDA); a node's
 * parent by CM_Get_Parent; its status by CM_Get_DevNode_Status. The drive
 * letters are the node's Enum key's CurrentDriveLetterAssignment, where the
 * 98 storage stack writes them (as read in xHCI98 3.6.0.0
 * by xhcitr.c (rst_let9x and the DiskDrive case of its node reading)). Reads only: nothing is opened for
 * writing. */

#include <windows.h>
#include <string.h>

#include "rdcu_inst_bdk.h"

typedef DWORD (WINAPI *BDKW_LOCATE)(DWORD *, char *, ULONG);
typedef DWORD (WINAPI *BDKW_REL)(DWORD *, DWORD, ULONG);
typedef DWORD (WINAPI *BDKW_ID)(DWORD, char *, ULONG, ULONG);
typedef DWORD (WINAPI *BDKW_STATUS)(ULONG *, ULONG *, DWORD, ULONG);

/* cfgmgr32.h's values, written here because the installer is built
 * without that header. */
#define BDKW_CR_SUCCESS         0x00000000UL
#define BDKW_CR_NO_SUCH_DEVNODE 0x0000000DUL
#define BDKW_DN_STARTED         0x00000008UL
#define BDKW_DN_HAS_PROBLEM     0x00000400UL

typedef struct BDKW {
    BDKW_LOCATE Locate;
    BDKW_REL Child;
    BDKW_REL Sibling;
    BDKW_REL Parent;
    BDKW_ID Id;
    BDKW_STATUS Status;
    DWORD Nodes[BDK_NODES_MAX];
    unsigned long Count;
    int Walked;                 /* 1 walked whole, -1 not               */
} BDKW;

static BDKW bdkw;

/* The tree walked once, depth first, into Nodes. */
static void walk(BDKW *w)
{
    DWORD stack[BDK_DEPTH * 4];
    unsigned depth = 0;
    DWORD root;
    DWORD dn;
    DWORD next;
    DWORD cr;

    w->Walked = -1;
    w->Count = 0;
    if (w->Locate(&root, NULL, 0) != BDKW_CR_SUCCESS) {
        return;
    }
    dn = root;
    for (;;) {
        if (w->Count >= BDK_NODES_MAX) {
            return;
        }
        w->Nodes[w->Count++] = dn;
        cr = w->Child(&next, dn, 0);
        if (cr == BDKW_CR_SUCCESS) {
            if (depth >= sizeof(stack) / sizeof(stack[0])) {
                return;
            }
            stack[depth++] = dn;
            dn = next;
            continue;
        }
        if (cr != BDKW_CR_NO_SUCH_DEVNODE) {
            return;
        }
        for (;;) {
            if (dn == root) {
                w->Walked = 1;
                return;
            }
            cr = w->Sibling(&next, dn, 0);
            if (cr == BDKW_CR_SUCCESS) {
                dn = next;
                break;
            }
            if (cr != BDKW_CR_NO_SUCH_DEVNODE || depth == 0) {
                return;
            }
            dn = stack[--depth];
        }
    }
}

static int w_node(void *ctx, unsigned long index, char *id, size_t cap)
{
    BDKW *w = (BDKW *)ctx;

    if (w->Walked == 0) {
        walk(w);
    }
    if (w->Walked != 1) {
        return BDK_UNREADABLE;
    }
    if (index >= w->Count) {
        return BDK_ABSENT;
    }
    if (w->Id(w->Nodes[index], id, (ULONG)cap, 0) != BDKW_CR_SUCCESS) {
        return BDK_UNREADABLE;
    }
    id[cap - 1] = '\0';
    return BDK_PRESENT;
}

int inst_bdk_letters(const char *id, char *buf, size_t cap)
{
    char path[BDK_ID_CHARS + 8];
    BYTE raw[64];
    DWORD n = sizeof(raw);
    DWORD type = 0;
    DWORD i;
    size_t o = 0;
    HKEY k;
    LONG e;

    buf[0] = '\0';
    if (strlen(id) + 6 > sizeof(path)) {
        return BDK_UNREADABLE;
    }
    strcpy(path, "Enum\\");
    strcat(path, id);
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k);
    if (e == ERROR_FILE_NOT_FOUND) {
        /* A node with no Enum key of its own (the tree's root may have
         * none) holds no letter; a disk's letters are kept in its key, so
         * a disk missing it leaves the letter unheld, which is unread. */
        return BDK_ABSENT;
    }
    if (e != ERROR_SUCCESS) {
        return BDK_UNREADABLE;
    }
    e = RegQueryValueExA(k, "CurrentDriveLetterAssignment", NULL, &type, raw,
                         &n);
    RegCloseKey(k);
    if (e == ERROR_FILE_NOT_FOUND) {
        return BDK_ABSENT;
    }
    if (e != ERROR_SUCCESS || (type != REG_SZ && type != REG_BINARY)) {
        return BDK_UNREADABLE;
    }
    for (i = 0; i < n; i++) {
        char c = (char)raw[i];

        if (c == '\0') {
            if (type == REG_SZ) {
                break;
            }
            continue;
        }
        if (o + 1 >= cap) {
            return BDK_UNREADABLE;
        }
        buf[o++] = c;
    }
    buf[o] = '\0';
    return BDK_PRESENT;
}

static int w_letters(void *ctx, const char *id, char *buf, size_t cap)
{
    (void)ctx;
    return inst_bdk_letters(id, buf, cap);
}

static int w_parent(void *ctx, const char *id, char *buf, size_t cap)
{
    BDKW *w = (BDKW *)ctx;
    char tmp[BDK_ID_CHARS];
    DWORD dn;
    DWORD up;
    DWORD cr;

    if (strlen(id) + 1 > sizeof(tmp)) {
        return BDK_UNREADABLE;
    }
    strcpy(tmp, id);
    if (w->Locate(&dn, tmp, 0) != BDKW_CR_SUCCESS) {
        return BDK_UNREADABLE;
    }
    cr = w->Parent(&up, dn, 0);
    if (cr == BDKW_CR_NO_SUCH_DEVNODE) {
        return BDK_ABSENT;
    }
    if (cr != BDKW_CR_SUCCESS ||
        w->Id(up, buf, (ULONG)cap, 0) != BDKW_CR_SUCCESS) {
        return BDK_UNREADABLE;
    }
    buf[cap - 1] = '\0';
    return BDK_PRESENT;
}

static int w_started(void *ctx, const char *id)
{
    BDKW *w = (BDKW *)ctx;
    char tmp[BDK_ID_CHARS];
    ULONG status = 0;
    ULONG problem = 0;
    DWORD dn;

    if (strlen(id) + 1 > sizeof(tmp)) {
        return BDK_UNREADABLE;
    }
    strcpy(tmp, id);
    if (w->Locate(&dn, tmp, 0) != BDKW_CR_SUCCESS ||
        w->Status(&status, &problem, dn, 0) != BDKW_CR_SUCCESS) {
        return BDK_UNREADABLE;
    }
    return (status & BDKW_DN_STARTED) != 0 &&
           (status & BDKW_DN_HAS_PROBLEM) == 0 && problem == 0;
}

static void (*bdkwLog)(const char *line);

static void w_log(void *ctx, const char *line)
{
    (void)ctx;
    if (bdkwLog) bdkwLog(line);
}

static int bindModule(HMODULE cm)
{
    memset(&bdkw, 0, sizeof(bdkw));
    if (!cm) return 0;
    bdkw.Locate = (BDKW_LOCATE)GetProcAddress(cm, "CM_Locate_DevNodeA");
    bdkw.Child = (BDKW_REL)GetProcAddress(cm, "CM_Get_Child");
    bdkw.Sibling = (BDKW_REL)GetProcAddress(cm, "CM_Get_Sibling");
    bdkw.Parent = (BDKW_REL)GetProcAddress(cm, "CM_Get_Parent");
    bdkw.Id = (BDKW_ID)GetProcAddress(cm, "CM_Get_Device_IDA");
    bdkw.Status = (BDKW_STATUS)GetProcAddress(cm, "CM_Get_DevNode_Status");
    return bdkw.Locate && bdkw.Child && bdkw.Sibling && bdkw.Parent &&
           bdkw.Id && bdkw.Status;
}

#ifdef RDCUB_BDK_READER
#include "rdcu_inst_bdkw.h"

/* Use the live chain, including hubs with no storage or PCI binding.
 * The caller holds the module used for the completed walk. */
int inst_bdk_walk_ancestor(const char *id, const char *ancestor)
{
    char from[BDK_ID_CHARS], to[BDK_ID_CHARS];
    DWORD node, target, parent;
    unsigned depth;
    if (bdkw.Walked != 1 || strlen(id) >= sizeof(from) ||
        strlen(ancestor) >= sizeof(to)) return 0;
    strcpy(from, id);
    strcpy(to, ancestor);
    if (bdkw.Locate(&node, from, 0) != BDKW_CR_SUCCESS ||
        bdkw.Locate(&target, to, 0) != BDKW_CR_SUCCESS || node == target) return 0;
    for (depth = 0; depth < BDK_DEPTH * 4; ++depth) {
        if (bdkw.Parent(&parent, node, 0) != BDKW_CR_SUCCESS || node == parent) return 0;
        if (parent == target) return 1;
        node = parent;
    }
    return 0;
}

int inst_bdk_walk_module(HMODULE cm, BDKW_VISIT visit, void *context)
{
    unsigned long i, status, problem;
    DWORD parent;
    char id[BDK_ID_CHARS], parentId[BDK_ID_CHARS];
    if (!bindModule(cm)) return 0;
    walk(&bdkw);
    if (bdkw.Walked != 1) return 0;
    for (i = 1; i < bdkw.Count; ++i) {
        DWORD node = bdkw.Nodes[i];
        if (bdkw.Id(node, id, sizeof(id), 0) ||
            bdkw.Parent(&parent, node, 0) ||
            bdkw.Id(parent, parentId, sizeof(parentId), 0) ||
            bdkw.Status(&status, &problem, node, 0) ||
            !memchr(id, 0, sizeof(id)) || !memchr(parentId, 0, sizeof(parentId)) ||
            !visit(context, id, parentId, status,
                   status & BDKW_DN_HAS_PROBLEM ? problem : 0)) return 0;
    }
    return 1;
}
#endif

/* Resolve each time so callers can recheck after consent. The caller keeps
 * the module loaded across this read. */
void inst_bdk_read_module(HMODULE cm, char letter, BDK_PATH *path,
                           void (*log)(const char *line))
{
    BDK_IO io;
    memset(path, 0, sizeof(*path));
    if (!bindModule(cm)) {
        path->State = -1;
        if (log) log("windows disk (98 SE, ME): not read: CFGMGR32 routines missing");
        return;
    }
    memset(&io, 0, sizeof(io));
    io.Ctx = &bdkw;
    io.Node = w_node;
    io.Letters = w_letters;
    io.Parent = w_parent;
    io.Started = w_started;
    io.Letter = letter;
    bdkwLog = log;
    io.Log = w_log;
    inst_bdk_read(&io, path);
}
