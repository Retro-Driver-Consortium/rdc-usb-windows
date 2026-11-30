/*
 * test_bootp.c - whether the disk Windows starts from sits below a devnode
 * that names a filter (src/installer/rdcu_inst_bootp.c; design record 23
 * section 5.14; roadmap task 44.32). This project's own suite.
 *
 * The unit asks Windows: the volume's disk number and its extents through
 * DeviceIoControl, the disks' devnodes through SetupAPI's disk interface
 * class, and each devnode's parent and filters through the configuration
 * manager. Every one of those routines is supplied here, over a fixture of
 * a device tree; fakewin/windows.h and fakewin/setupapi.h put the shapes
 * first on the compiler's include path, so the unit compiles on a host with
 * no Windows header and runs against nothing but these fakes. inst_sys_load
 * is the suite's too, and the verdict itself (inst_bp_prop_verdict) is the
 * installer's own, linked from rdcu_inst_core.c.
 *
 * The cases are the record's: the volume's disk read by its own number and,
 * where that fails, by one extent; more than one extent; a filter on the
 * disk, above it and at the root; and a read that fails at every step of
 * the walk. A fixture that answers what real Windows answers is what makes
 * a wrong answer of the unit visible.
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include <windows.h>
#include <setupapi.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_bootp.h"

#define NONE 0xFFFFFFFFUL

/* A filter value: the MULTI_SZ's bytes (both NULs at the end) or none. */
typedef struct VAL {
    const char *Data;
    ULONG Bytes;
} VAL;

#define V(s)    { s, (ULONG)sizeof(s) }
#define NOVAL   { NULL, 0 }

/* A devnode: its number, its parent's (NONE at the root), the instance id
 * the configuration manager knows it by, and its filters. */
typedef struct NODE {
    DWORD Inst;
    DWORD Parent;
    const char *Id;
    VAL Upper;
    VAL Lower;
} NODE;

/* A present disk: the device path its interface gives, the disk number its
 * handle answers and the devnode behind the interface. */
typedef struct DISK {
    const char *Path;
    DWORD Number;
    DWORD Inst;
} DISK;

typedef struct FIX {
    const NODE *Nodes;
    int NodeCount;
    const DISK *Disks;
    int DiskCount;
    DWORD SystemDisk;       /* what the Windows volume answers         */
    int NumberOk;           /* GET_DEVICE_NUMBER answers               */
    int ExtentsOk;          /* an extent list answers                  */
    DWORD Extents;          /* its count                               */
    int VolumeOpenFail;     /* the volume cannot be opened             */
    DWORD PropFail;         /* this devnode's filter read fails        */
    DWORD PropWrongType;    /* this devnode's value is another type    */
    DWORD Overclaim;        /* this devnode claims more than it wrote  */
    DWORD ParentFail;       /* this devnode's parent cannot be read    */
    int BadNeedIndex;       /* this disk's detail size is odd, -1 none */
    const char *Omit;       /* the routine GetProcAddress does not give */
    int SysLoadFail;        /* inst_sys_load gives nothing             */
    int SysDirMode;         /* 0 "C:\WINDOWS", 1 empty, 2 no drive     */
    int LocateRootFail;     /* the root's devnode cannot be located    */
} FIX;

static FIX fix;

#define SA_MOD ((HMODULE)(DWORD)1)
#define CM_MOD ((HMODULE)(DWORD)2)

#define IOCTL_GET_DEVICE_NUMBER  0x002D1080UL
#define IOCTL_GET_DISK_EXTENTS   0x00560000UL
#define DRP_UPPERFILTERS         0x12UL
#define DRP_LOWERFILTERS         0x13UL
#define CR_SUCCESS               0UL
#define CR_FAILURE               0x13UL
#define CR_BUFFER_SMALL          0x1AU
#define CR_NO_SUCH_VALUE         0x25UL
#define CR_NO_SUCH_DEVNODE       0x1CU
#define MULTI_SZ                 7UL

/* The platform's structures as the unit places their bytes. */
typedef struct {
    DWORD DeviceType;
    DWORD DeviceNumber;
    DWORD PartitionNumber;
} BPN;

typedef struct {
    DWORD Count;
    DWORD Pad;
    DWORD Disk;
    DWORD Pad2;
    DWORD OffLo;
    DWORD OffHi;
    DWORD LenLo;
    DWORD LenHi;
} BPX;

/* A handle the fakes gave out: the volume, or a disk of the list. */
#define FH_MAX 16
typedef struct {
    int Used;
    int Volume;
    int Index;
} FH;

static FH fh[FH_MAX];
static int lastIndex;       /* the interface the detail call answers  */

static const NODE *node_of(DWORD inst)
{
    int i;

    for (i = 0; i < fix.NodeCount; i++) {
        if (fix.Nodes[i].Inst == inst) {
            return &fix.Nodes[i];
        }
    }
    return NULL;
}

static int eq_ci(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        int x = (*a >= 'A' && *a <= 'Z') ? *a - 'A' + 'a' : *a;
        int y = (*b >= 'A' && *b <= 'Z') ? *b - 'A' + 'a' : *b;
        if (x != y) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

HMODULE inst_sys_load(const char *name)
{
    if (fix.SysLoadFail) {
        return NULL;
    }
    if (strcmp(name, "setupapi.dll") == 0) {
        return SA_MOD;
    }
    if (strcmp(name, "cfgmgr32.dll") == 0) {
        return CM_MOD;
    }
    return NULL;
}

HANDLE WINAPI CreateFileA(LPCSTR path, DWORD access, DWORD share,
                          LPSECURITY_ATTRIBUTES sa, DWORD disposition,
                          DWORD flags, HANDLE tmpl)
{
    int i;
    int k;

    (void)access;
    (void)share;
    (void)sa;
    (void)disposition;
    (void)flags;
    (void)tmpl;
    if (strcmp(path, "\\\\.\\C:") == 0) {
        if (fix.VolumeOpenFail) {
            return INVALID_HANDLE_VALUE;
        }
        for (k = 0; k < FH_MAX; k++) {
            if (!fh[k].Used) {
                fh[k].Used = 1;
                fh[k].Volume = 1;
                fh[k].Index = -1;
                return (HANDLE)&fh[k];
            }
        }
        return INVALID_HANDLE_VALUE;
    }
    for (i = 0; i < fix.DiskCount; i++) {
        if (strcmp(path, fix.Disks[i].Path) == 0) {
            for (k = 0; k < FH_MAX; k++) {
                if (!fh[k].Used) {
                    fh[k].Used = 1;
                    fh[k].Volume = 0;
                    fh[k].Index = i;
                    return (HANDLE)&fh[k];
                }
            }
        }
    }
    return INVALID_HANDLE_VALUE;
}

BOOL WINAPI DeviceIoControl(HANDLE h, DWORD code, PVOID in, DWORD inBytes,
                            PVOID out, DWORD outBytes, LPDWORD got,
                            PVOID overlapped)
{
    FH *f = (FH *)h;
    BPN *n;
    BPX *x;

    (void)in;
    (void)inBytes;
    (void)overlapped;
    if (f == NULL || !f->Used) {
        return FALSE;
    }
    if (code == IOCTL_GET_DEVICE_NUMBER) {
        if (out == NULL || outBytes < (DWORD)sizeof(BPN)) {
            return FALSE;
        }
        if (f->Volume && !fix.NumberOk) {
            return FALSE;
        }
        n = (BPN *)out;
        n->DeviceType = 7;
        n->DeviceNumber = f->Volume ? fix.SystemDisk
                                    : fix.Disks[f->Index].Number;
        n->PartitionNumber = 0;
        if (got != NULL) {
            *got = (DWORD)sizeof(BPN);
        }
        return TRUE;
    }
    if (code == IOCTL_GET_DISK_EXTENTS) {
        if (!f->Volume || !fix.ExtentsOk || out == NULL ||
            outBytes < (DWORD)sizeof(BPX)) {
            return FALSE;
        }
        x = (BPX *)out;
        memset(x, 0, sizeof(*x));
        x->Count = fix.Extents;
        x->Disk = f->Volume ? fix.SystemDisk : 0;
        if (got != NULL) {
            *got = (DWORD)sizeof(BPX);
        }
        return TRUE;
    }
    return FALSE;
}

BOOL WINAPI CloseHandle(HANDLE h)
{
    FH *f = (FH *)h;

    if (f != NULL) {
        f->Used = 0;
    }
    return TRUE;
}

UINT WINAPI GetSystemDirectoryA(LPSTR buf, UINT cap)
{
    const char *dir = "C:\\WINDOWS";

    if (fix.SysDirMode == 1) {
        dir = "";
    } else if (fix.SysDirMode == 2) {
        dir = "WINDOWS";
    }
    if ((UINT)strlen(dir) + 1 > cap) {
        return 0;
    }
    strcpy(buf, dir);
    return (UINT)strlen(dir);
}

static HDEVINFO WINAPI f_classdevs(const GUID *guid, PCSTR enumerator,
                                   HWND parent, DWORD flags)
{
    (void)guid;
    (void)enumerator;
    (void)parent;
    (void)flags;
    return (HDEVINFO)(DWORD)1;
}

static BOOL WINAPI f_enumif(HDEVINFO set, PSP_DEVINFO_DATA dev,
                            const GUID *guid, DWORD index,
                            PSP_DEVICE_INTERFACE_DATA ifd)
{
    (void)set;
    (void)dev;
    (void)guid;
    if ((int)index >= fix.DiskCount) {
        return FALSE;
    }
    lastIndex = (int)index;
    ifd->cbSize = sizeof(*ifd);
    ifd->Flags = 1;
    return TRUE;
}

static BOOL WINAPI f_ifdetail(HDEVINFO set, PSP_DEVICE_INTERFACE_DATA ifd,
                              PSP_DEVICE_INTERFACE_DETAIL_DATA_A detail,
                              DWORD size, PDWORD need,
                              PSP_DEVINFO_DATA dev)
{
    DWORD want;

    (void)set;
    (void)ifd;
    (void)size;
    if (fix.BadNeedIndex == lastIndex) {
        if (need != NULL) {
            *need = 4;
        }
        return FALSE;
    }
    want = (DWORD)(sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A) +
                   strlen(fix.Disks[lastIndex].Path) + 1);
    if (detail == NULL) {
        if (need != NULL) {
            *need = want;
        }
        return FALSE;
    }
    if (size < (DWORD)sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A)) {
        return FALSE;
    }
    detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A);
    strcpy(detail->DevicePath, fix.Disks[lastIndex].Path);
    if (dev != NULL) {
        dev->cbSize = sizeof(*dev);
        dev->DevInst = fix.Disks[lastIndex].Inst;
    }
    return TRUE;
}

static BOOL WINAPI f_destroy(HDEVINFO set)
{
    (void)set;
    return TRUE;
}

static DWORD WINAPI f_locate(DWORD *dn, char *id, ULONG flags)
{
    int i;

    (void)flags;
    if (id == NULL || id[0] == '\0') {
        if (fix.LocateRootFail) {
            return CR_NO_SUCH_DEVNODE;
        }
        for (i = 0; i < fix.NodeCount; i++) {
            if (fix.Nodes[i].Parent == NONE) {
                *dn = fix.Nodes[i].Inst;
                return CR_SUCCESS;
            }
        }
        return CR_NO_SUCH_DEVNODE;
    }
    for (i = 0; i < fix.NodeCount; i++) {
        if (fix.Nodes[i].Id[0] != '\0' && eq_ci(fix.Nodes[i].Id, id)) {
            *dn = fix.Nodes[i].Inst;
            return CR_SUCCESS;
        }
    }
    return CR_NO_SUCH_DEVNODE;
}

static DWORD WINAPI f_parent(DWORD *up, DWORD dn, ULONG flags)
{
    const NODE *n = node_of(dn);

    (void)flags;
    if (n == NULL || n->Parent == NONE || fix.ParentFail == dn) {
        return CR_NO_SUCH_DEVNODE;
    }
    *up = n->Parent;
    return CR_SUCCESS;
}

static DWORD WINAPI f_prop(DWORD dn, ULONG which, ULONG *type, void *buf,
                           ULONG *len, ULONG flags)
{
    const NODE *n = node_of(dn);
    const VAL *v;

    (void)flags;
    if (n == NULL) {
        return CR_NO_SUCH_DEVNODE;
    }
    if (fix.PropFail == dn) {
        return CR_FAILURE;
    }
    v = which == DRP_UPPERFILTERS ? &n->Upper : &n->Lower;
    if (v->Data == NULL) {
        return CR_NO_SUCH_VALUE;
    }
    if (fix.PropWrongType == dn) {
        *type = REG_SZ;
        if (*len >= 2) {
            ((char *)buf)[0] = 'x';
            ((char *)buf)[1] = '\0';
        }
        *len = 2;
        return CR_SUCCESS;
    }
    if (fix.Overclaim == dn) {
        /* The success claims more than the caller's buffer holds. */
        *type = MULTI_SZ;
        *len = *len + v->Bytes;
        return CR_SUCCESS;
    }
    if (*len < v->Bytes) {
        *len = v->Bytes;
        return CR_BUFFER_SMALL;
    }
    memcpy(buf, v->Data, v->Bytes);
    *type = MULTI_SZ;
    *len = v->Bytes;
    return CR_SUCCESS;
}

FARPROC WINAPI GetProcAddress(HMODULE module, LPCSTR name)
{
    if (fix.Omit != NULL && strcmp(name, fix.Omit) == 0) {
        return NULL;
    }
    if (module == SA_MOD) {
        if (strcmp(name, "SetupDiGetClassDevsA") == 0) {
            return (FARPROC)f_classdevs;
        }
        if (strcmp(name, "SetupDiEnumDeviceInterfaces") == 0) {
            return (FARPROC)f_enumif;
        }
        if (strcmp(name, "SetupDiGetDeviceInterfaceDetailA") == 0) {
            return (FARPROC)f_ifdetail;
        }
        if (strcmp(name, "SetupDiDestroyDeviceInfoList") == 0) {
            return (FARPROC)f_destroy;
        }
    }
    if (module == CM_MOD) {
        if (strcmp(name, "CM_Get_Parent") == 0) {
            return (FARPROC)f_parent;
        }
        if (strcmp(name, "CM_Locate_DevNodeA") == 0) {
            return (FARPROC)f_locate;
        }
        if (strcmp(name, "CM_Get_DevNode_Registry_PropertyA") == 0) {
            return (FARPROC)f_prop;
        }
    }
    return NULL;
}

BOOL WINAPI FreeLibrary(HMODULE module)
{
    (void)module;
    return TRUE;
}

/* ---- the fixture ------------------------------------------------------- */

static const NODE baseNodes[] = {
    { 0, NONE, "HTREE\\ROOT\\0", NOVAL, NOVAL },
    { 1, 0, "PCI\\VEN_8086&DEV_7111\\BUS_00", NOVAL, NOVAL },
    { 2, 1, "SCSI\\ADAPTER\\0000", NOVAL, NOVAL },
    { 3, 2, "SCSI\\DISK&VEN_SYS\\0000", NOVAL, NOVAL },
    { 4, 0, "USB\\VID_0001&PID_0002\\0000", NOVAL, NOVAL }
};

/* The disk holding the Windows folder (number 0) is not the first the disk
 * interface class enumerates; the right one is second. */
static const DISK baseDisks[] = {
    { "\\\\?\\scsi#disk#2", 1, 4 },
    { "\\\\?\\scsi#disk#1", 0, 3 }
};

static NODE nodes[80];

static void fixtures(void)
{
    memset(&fix, 0, sizeof(fix));
    memset(fh, 0, sizeof(fh));
    lastIndex = 0;
    memset(nodes, 0, sizeof(nodes));
    memcpy(nodes, baseNodes, sizeof(baseNodes));
    fix.Nodes = nodes;
    fix.NodeCount = 5;
    fix.Disks = baseDisks;
    fix.DiskCount = 2;
    fix.NumberOk = 1;
    fix.Extents = 1;
    fix.BadNeedIndex = -1;
    /* NONE, not 0: the root's devnode number is 0. */
    fix.PropFail = NONE;
    fix.PropWrongType = NONE;
    fix.Overclaim = NONE;
    fix.ParentFail = NONE;
}

static void filter(NODE *n, int upper, const char *data, ULONG bytes)
{
    if (upper) {
        n->Upper.Data = data;
        n->Upper.Bytes = bytes;
    } else {
        n->Lower.Data = data;
        n->Lower.Bytes = bytes;
    }
}

/* A chain of count devnodes from the disk (number 3) to the root. */
static void chain(int count)
{
    int i;

    fixtures();
    for (i = 0; i < count; i++) {
        nodes[i].Inst = (DWORD)(3 + i);
        nodes[i].Parent = i == count - 1 ? NONE : (DWORD)(3 + i + 1);
        nodes[i].Id = "CHAIN\\NODE";
    }
    fix.NodeCount = count;
}

static int names(const char *svc)
{
    return inst_boot_path_names(svc);
}

static int has(const char *id)
{
    return inst_boot_path_has(id);
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    static const char upX[] = "xhcicm\0";
    static const char upX2[] = "xhcicm\0other\0";
    static const char upOther[] = "other\0";
    static const char upLike[] = "rdcuxhcicm\0";
    static const char upNear[] = "xhcicm2\0";
    static const char upCase[] = "XHCICM\0";
    static const char wantId[] = "SCSI\\DISK&VEN_SYS\\0000";
    static const char *const procs[] = {
        "SetupDiGetClassDevsA", "SetupDiEnumDeviceInterfaces",
        "SetupDiGetDeviceInterfaceDetailA", "SetupDiDestroyDeviceInfoList",
        "CM_Get_Parent", "CM_Locate_DevNodeA",
        "CM_Get_DevNode_Registry_PropertyA" };
    char big[1200];
    char longId[600];
    int i;

    /* One extent: the volume answers only the extent list. */
    fixtures();
    fix.NumberOk = 0;
    fix.ExtentsOk = 1;
    fix.Extents = 1;
    CHECK_EQ(names("xhcicm"), 0, "one extent, no filter: 0");
    filter(&nodes[2], 1, upX, (ULONG)sizeof(upX));
    CHECK_EQ(names("xhcicm"), 1, "one extent, a filter above the disk: 1");
    filter(&nodes[2], 1, NULL, 0);
    fix.Extents = 2;
    CHECK_EQ(names("xhcicm"), -1, "several extents: unread, -1");
    CHECK_EQ(has(wantId), -1, "several extents: has() unread too");
    fix.ExtentsOk = 0;
    fix.Extents = 1;
    CHECK_EQ(names("xhcicm"), -1, "neither read of the volume: -1");

    /* The disk's own number, no filters: the walk to the root says 0. */
    fixtures();
    CHECK_EQ(names("xhcicm"), 0, "no filter on the chain: 0");
    CHECK_EQ(names(""), 0, "an empty service name: 0");
    CHECK_EQ(names("other"), 0, "another name: 0");
    filter(&nodes[4], 1, upX, (ULONG)sizeof(upX));
    CHECK_EQ(names("xhcicm"), 0, "a filter off the chain: ignored, 0");
    filter(&nodes[4], 1, NULL, 0);

    /* A filter on the disk, above it and at the root. */
    filter(&nodes[3], 1, upX, (ULONG)sizeof(upX));
    CHECK_EQ(names("xhcicm"), 1, "the disk itself names it: 1");
    CHECK_EQ(names("other"), 0, "the disk names another: 0");
    filter(&nodes[3], 1, NULL, 0);

    filter(&nodes[2], 0, upX, (ULONG)sizeof(upX));
    CHECK_EQ(names("xhcicm"), 1, "a lower filter above the disk: 1");
    filter(&nodes[2], 0, NULL, 0);

    filter(&nodes[1], 1, upX, (ULONG)sizeof(upX));
    CHECK_EQ(names("xhcicm"), 1, "a filter on the bus above the disk: 1");
    filter(&nodes[1], 1, NULL, 0);

    filter(&nodes[0], 1, upX, (ULONG)sizeof(upX));
    CHECK_EQ(names("xhcicm"), 1, "a filter on the root: 1");
    filter(&nodes[0], 1, NULL, 0);

    /* The name is compared whole, without regard to case. */
    filter(&nodes[2], 1, upX2, (ULONG)sizeof(upX2));
    CHECK_EQ(names("xhcicm"), 1, "the second entry of the value: 1");
    CHECK_EQ(names("other"), 1, "the first entry of the value: 1");
    filter(&nodes[2], 1, upOther, (ULONG)sizeof(upOther));
    CHECK_EQ(names("xhcicm"), 0, "another name only: 0");
    filter(&nodes[2], 1, upLike, (ULONG)sizeof(upLike));
    CHECK_EQ(names("xhcicm"), 0, "a name it is a part of: 0");
    filter(&nodes[2], 1, upNear, (ULONG)sizeof(upNear));
    CHECK_EQ(names("xhcicm"), 0, "a name it is a part of, after: 0");
    filter(&nodes[2], 1, upCase, (ULONG)sizeof(upCase));
    CHECK_EQ(names("xhcicm"), 1, "the same name in capitals: 1");
    filter(&nodes[2], 1, NULL, 0);

    /* A value larger than the first buffer: read again with its size. */
    memset(big, 'a', sizeof(big));
    big[sizeof(big) - 9] = '\0';
    memcpy(big + sizeof(big) - 8, "xhcicm", 6);
    big[sizeof(big) - 2] = '\0';
    big[sizeof(big) - 1] = '\0';
    filter(&nodes[2], 1, big, (ULONG)sizeof(big));
    CHECK_EQ(names("xhcicm"), 1, "a value grown past the first buffer: 1");
    CHECK_EQ(names("other"), 0, "the grown value, another name: 0");
    filter(&nodes[2], 1, NULL, 0);

    /* A read that fails at any step proves nothing. */
    fixtures();
    fix.PropFail = 2;
    CHECK_EQ(names("xhcicm"), -1, "a filter read that fails: -1");
    fixtures();
    filter(&nodes[1], 1, upX, (ULONG)sizeof(upX));
    fix.PropWrongType = 1;
    CHECK_EQ(names("xhcicm"), -1, "a filter of another type: -1");
    fixtures();
    filter(&nodes[2], 1, upX, (ULONG)sizeof(upX));
    fix.Overclaim = 2;
    CHECK_EQ(names("xhcicm"), -1, "a read claiming more than the buffer: -1");
    fixtures();
    fix.ParentFail = 1;
    CHECK_EQ(names("xhcicm"), -1, "a parent that cannot be read: -1");
    fixtures();
    fix.LocateRootFail = 1;
    CHECK_EQ(names("xhcicm"), -1, "the root not located: -1");

    /* The disk itself not found: every read of it unread. */
    fixtures();
    fix.SystemDisk = 7;
    CHECK_EQ(names("xhcicm"), -1, "no disk answers the volume's number: -1");
    fixtures();
    fix.DiskCount = 0;
    CHECK_EQ(names("xhcicm"), -1, "no disk interface present: -1");
    fixtures();
    fix.VolumeOpenFail = 1;
    CHECK_EQ(names("xhcicm"), -1, "the volume not opened: -1");
    fixtures();
    fix.SysDirMode = 1;
    CHECK_EQ(names("xhcicm"), -1, "the system directory empty: -1");
    fixtures();
    fix.SysDirMode = 2;
    CHECK_EQ(names("xhcicm"), -1, "the system directory not on a drive: -1");
    fixtures();
    fix.SysLoadFail = 1;
    CHECK_EQ(names("xhcicm"), -1, "no library loaded: -1");

    /* A detail size the unit refuses leaves the disk unread. */
    fixtures();
    fix.BadNeedIndex = 0;
    CHECK_EQ(names("xhcicm"), 0,
             "one disk's detail size odd, the other read: 0");
    fixtures();
    fix.BadNeedIndex = 1;
    CHECK_EQ(names("xhcicm"), -1, "every disk's detail size odd: -1");

    /* Every routine the walk needs, absent in turn. */
    for (i = 0; i < (int)(sizeof(procs) / sizeof(procs[0])); i++) {
        fixtures();
        fix.Omit = procs[i];
        CHECK_EQ(names("xhcicm"), -1, "a routine missing: -1");
    }

    /* inst_boot_path_has: the disk's devnode and every ancestor, no other. */
    fixtures();
    CHECK_EQ(has(wantId), 1, "has: the disk's own devnode: 1");
    CHECK_EQ(has("SCSI\\ADAPTER\\0000"), 1, "has: its parent: 1");
    CHECK_EQ(has("PCI\\VEN_8086&DEV_7111\\BUS_00"), 1, "has: its parent: 1");
    CHECK_EQ(has("HTREE\\ROOT\\0"), 1, "has: the root: 1");
    CHECK_EQ(has("USB\\VID_0001&PID_0002\\0000"), 0, "has: another branch: 0");
    CHECK_EQ(has("scsi\\disk&ven_sys\\0000"), 1, "has: the id without case: 1");
    CHECK_EQ(has("MISSING"), -1, "has: no such devnode: -1");
    CHECK_EQ(inst_boot_path_has(NULL), -1, "has: no id: -1");
    memset(longId, 'a', sizeof(longId));
    longId[sizeof(longId) - 1] = '\0';
    CHECK_EQ(inst_boot_path_has(longId), -1, "has: an id too long: -1");
    fixtures();
    fix.Extents = 2;
    fix.NumberOk = 0;
    fix.ExtentsOk = 1;
    CHECK_EQ(has(wantId), -1, "has: several extents: -1");
    fixtures();
    fix.PropFail = 2;
    CHECK_EQ(has(wantId), 1, "has: a filter read not needed: 1");

    /* A chain longer than the walk's bound proves nothing; one at the
     * bound reaches the root. */
    chain(65);
    CHECK_EQ(names("xhcicm"), -1, "a chain longer than the bound: -1");
    chain(64);
    CHECK_EQ(names("xhcicm"), 0, "a chain at the bound reaches the root: 0");
    filter(&nodes[3], 1, upX, (ULONG)sizeof(upX));
    CHECK_EQ(names("xhcicm"), 1, "a filter at the bound: 1");

    printf("test_bootp: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
