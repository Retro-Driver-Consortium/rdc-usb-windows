/* Record 0083: Windows 95 route glue over file and devnode fixtures. */
#include "rdcu_nodialog.h"
#define FX_FILE_MAX 64
#include "ext_route_fixture.h"
#include "../installer/rdcu_inst_w95w.h"
#include "../installer/rdcu_inst_wwdm.h"
#include "../installer/rdcu_inst_regstr.h"
#define W95_PATH MAX_PATH
#include "ext_w95w_types.h"
static int failRename, failHidMove, hidMoveHeld, failMidi, confirmed, question;
static const char *staticVxd, *lateHidHash;
static int wwdmKey, hidFoldersRemoved;
static DWORD staticVxdType;
static HKEY const wwdmHandle = (HKEY)&wwdmKey;
static const INST_W95_OPS *ops;
static INST_OPTS options;
static int bound, ctlState, helperCalls, helperVerdict, changed, wrongLoader;
static int cmPresent;
static int prnFake;             /* the class sets' runs */
static char record[W95_REC_BYTES];
static const char hosted_id[] = "USB\\VID_0403&PID_6001\\1-0000:00:05.0-1";
/* hashSwap: after the first hash of that file its bytes change (record 0250). */
static const char *hashSwapPath, *hashSwapTo;
static int file_hash(const char *p, char *h, DWORD *n)
{
    int r = fx_hash(p, n, h);
    if (r && hashSwapPath != NULL && strcmp(p, hashSwapPath) == 0) {
        strcpy(fx_file(p)->sha, hashSwapTo);
        hashSwapPath = NULL;
    }
    return r;
}
static int ctl_read(W95_CTL *c, int *classOnly)
{
    *classOnly = 0; c->Facts.HasDriver = bound;
    strcpy(c->Service, cmPresent ? "rdcucm" : bound ? "libusb0" : "");
    strcpy(c->DevLoader, wrongLoader ? "FOREIGN" : "*WDMKIT");
    return ctlState;
}
static int ask(int k, const char *p, char *b, size_t n)
{
    (void)p;
    question = k;
    return fx_answer(b, n);
}
static int confirm(const char *what) { (void)what; confirmed++; return 1; }
static int pfw_read(const char *pkg, int *present)
{
    (void)pkg;
    *present = 0;
    return 1;
}
static int ready(void) { return 1; }
static int stopped(void) { return 0; }
static void change(void) { changed++; }
static int job(int j, const char *id, const char *d, const char *inf, const char *classId, int force,
               int nocopy, char *detail, size_t cap)
{
    (void)d; (void)force; (void)detail; (void)cap;
    CHECK(saved, "record saved before helper job");
    if (prnFake) { CHECK(j == INST_DI_INSTALL, "a controller is only installed"); return INST_DI_V_INSTALLED; }
    CHECK(classId == NULL, "a remove job names no class-code model");
    (void)inf; (void)nocopy;
    CHECK(j == INST_DI_REMOVE && strcmp(id, hosted_id) == 0,
          "the helper only removes the recorded hosted binding");
    bound = 0;
    helperCalls++; return helperVerdict;
}
/* The save with this number (1 the first) and every later one fail. */
static int failSaveAt;
static int record_write(void)
{
    if (failSave) return 0;
    if (failSaveAt && --failSaveAt == 0) { failSaveAt = 1; return 0; }
    saved = inst_w95_rec_text(&rec, record, sizeof(record)); return saved;
}
static int recUnread, recFiles, recMoveFails, recMoveNoBytes;
static const char *recMoveFailFrom;
static int real_record_read(int take);
static int record_read(int repair)
{
    if (recFiles) return real_record_read(repair);
#ifdef W95_HAS_RECFROM
    recFrom = 0;    /* the fixture's record is always under its own name */
#endif
    memset(&rec, 0, sizeof(rec));
    if (recUnread) return -1;
    return inst_w95_rec_parse(record, &rec) ? 1 : 0;
}
static const char *failName;
static int put_file(const char *src, const char *to)
{
    char h[65]; CHECK(saved, "record saved before image copy");
    if (failCopy || (failName && strstr(src, failName)) || (failMidi && strstr(src, "rdcumidi.sys")) ||
        !file_hash(src, h, NULL)) return 0;
    fx_add(to, badCopy ? "changed" : h); writes++; return 1;
}
static HANDLE fx_create(const char *p, DWORD a, DWORD s, void *sa, DWORD c, DWORD flags, HANDLE t)
{
    (void)a; (void)s; (void)sa; (void)c; (void)flags; (void)t;
    CHECK(saved, "record saved before INF creation"); return (HANDLE)fx_add(p, "pending");
}
static BOOL fx_write(HANDLE h, const void *b, DWORD n, DWORD *w, void *o)
{
    FX_FILE *f = (FX_FILE *)h; (void)o;
    inst_sha256(b, n, f->sha); f->size = n; *w = n; writes++; return TRUE;
}
static BOOL fx_handle(HANDLE h) { (void)h; return TRUE; }
static DWORD fx_short(const char *p, char *b, DWORD n)
{
    inst_copy(b, fx_real(p), n);
    return strlen(b);
}
static const char *readOnlyPath;    /* neither deleted nor written over */
static int read_only(const char *p) { return readOnlyPath && _stricmp(p, readOnlyPath) == 0; }
static BOOL fx_setattr(const char *p, DWORD a)
{
    if (read_only(p) && a == FILE_ATTRIBUTE_NORMAL) readOnlyPath = NULL;
    return TRUE;
}
static int fx_copy(const char *src, const char *to, int exclusive)
{
    const FX_FILE *f = fx_file(src);
    if (exclusive && file_state(to) != 0) return 0;
    if (!exclusive) CHECK(saved, "audio record saved before copy");
    if (!f || f->state != 1 || read_only(to)) return 0;
    if (failMidi && strstr(src, "rdcumidi.sys")) return 0;
    if (failName && strstr(src, failName)) return 0;
    fx_add(to, failCopy || badCopy ? "changed" : f->sha);
    return !failCopy;
}
static int fx_move(const char *src, const char *to)
{
    FX_FILE *f = fx_file(src);
    if (lateHidHash && strstr(to, "hidclass.sys") != NULL) {
        fx_add(to, lateHidHash);
        lateHidHash = NULL;
    }
    if (!f || f->state != 1 || file_state(to) != 0) return 0;
    if (failRename && strstr(src, ".RD$")) return 0;
    if (failHidMove && strstr(src, "\\hidclass.RD$")) return 0;
    if (hidMoveHeld && strstr(src, "\\hidclass.RD~")) return 0;
    if (recFiles) {
        FX_FILE *d;
        if (recMoveFails || (recMoveFailFrom != NULL && strcmp(src, recMoveFailFrom) == 0))
            return 0;
        d = fx_add(to, f->sha);
        d->bytes = recMoveNoBytes ? NULL : f->bytes;
        d->size = recMoveNoBytes ? 0 : f->size;
        f->state = 0;
        return 1;
    }
    if (strstr(to, "rdcuau95.inf") || strstr(to, "rdcumd95.inf")) {
        CHECK(file_state("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuaud.sys") == 1 &&
              file_state("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumidi.sys") == 1,
              "both audio images are in place before an INF is visible");
    }
    fx_add(to, f->sha);
    f->state = 0;
    return 1;
}
static void fx_seterror(DWORD e) { attrError = e; }
#define inst_jrnw_copy(from, to, fresh, nt) fx_copy(from, to, fresh)
#define MoveFileA fx_move
#define SetLastError fx_seterror
#define CreateFileA fx_create
#define WriteFile fx_write
#define FlushFileBuffers fx_handle
#define CloseHandle fx_handle
#define GetShortPathNameA fx_short
#define SetFileAttributesA fx_setattr
static int scan(void) { nCtl = 0; return 1; }
/* recSwap: after the first read of that record file its bytes change. */
static const char *recSwapPath;
static char *recSwapTo;
static unsigned char *fx_rec_bytes(const char *p, unsigned long *n)
{
    unsigned char *b = file_read(p, n);
    if (b != NULL && recSwapPath != NULL && strcmp(p, recSwapPath) == 0) {
        FX_FILE *f = fx_file(p);
        f->bytes = recSwapTo;
        f->size = (unsigned long)strlen(recSwapTo);
        recSwapPath = NULL;
    }
    return b;
}
#define file_bytes fx_rec_bytes
#define note say
static DWORD fx_module(HANDLE h, char *p, DWORD n)
{
    (void)h;
    inst_copy(p, "C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE", n);
    return strlen(p);
}
#define GetModuleFileNameA fx_module
static UINT fx_windows(char *p, UINT n)
{
    inst_copy(p, "C:\\WIN", n);
    return strlen(p);
}
static BOOL fx_mkdir(const char *p, void *security)
{
    (void)p;
    (void)security;
    return TRUE;
}
#define GetWindowsDirectoryA fx_windows
#define CreateDirectoryA fx_mkdir
static void usbd_read(const char *p, W95_USBD_SEEN *s)
{
    memset(s, 0, sizeof(*s));
    s->State = file_state(p);
    s->VersionRead = s->Ours = s->State == 1;
}
/* These paths have no network, changed settings or controllers to give
 * back, and register no printer monitor. Fail if the route reaches them. */
static int prnRegisters;
static void prn_registered(void);
static int prn_register(void)
{
    if (prnFake) { prnRegisters++; prn_registered(); return 1; }
    CHECK(0, "unexpected printer registration");
    return 0;
}
static int set_write(const INST_OPTS *o)
{
    CHECK_EQ(o->SetCount, 0, "no settings in audio route");
    return 1;
}
static int gb_run(int failed, int restart, int steps, int allOk)
{
    CHECK(!gbAny && (allOk || helperVerdict == INST_DI_V_FAILED),
          "no controller give-back in audio route");
    return inst_exit_code(0, failed, restart, steps);
}
static void record_paths(char *a, char *b, char *c)
{ strcpy(a, "C:\\WIN\\RDCUW95.REC"); strcpy(b, "C:\\WIN\\RDCUW95.TMP"); strcpy(c, "C:\\WIN\\RDCUW95.BAK"); }
/* The actual remove_copies loop sees only the matching fixture files. */
static char findDir[512], findPattern[80]; static int findAt;
static BOOL fx_next(HANDLE h, WIN32_FIND_DATAA *fd)
{
    (void)h;
    while (++findAt < fileCount) {
        FX_FILE *f = &files[findAt]; const char *base = strrchr(f->path, '\\');
        if (!base || f->state != 1 || (size_t)(base - f->path) != strlen(findDir) || strncmp(f->path, findDir, strlen(findDir))) continue;
        base++;
        if (!strcmp(findPattern, "*.INF")) { const char *dot = strrchr(base, '.'); if (!dot || _stricmp(dot, ".inf")) continue; }
        else if (_stricmp(base, findPattern)) continue;
        memset(fd, 0, sizeof(*fd)); strcpy(fd->cFileName, base); return TRUE;
    }
    attrError = ERROR_NO_MORE_FILES; return FALSE;
}
static HANDLE fx_first(const char *p, WIN32_FIND_DATAA *fd)
{
    char *slash; strcpy(findDir, p); slash = strrchr(findDir, '\\'); strcpy(findPattern, slash + 1); *slash = 0; findAt = -1;
    if (fx_next((HANDLE)1, fd)) return (HANDLE)1;
    attrError = ERROR_FILE_NOT_FOUND; return INVALID_HANDLE_VALUE;
}
#define FindFirstFileA fx_first
#define FindNextFileA fx_next
#define FindClose fx_handle
/* Record 0250: the monitor key, absent unless a case sets it. */
#ifndef REG_BINARY
#define REG_BINARY 3
#endif
#ifndef KEY_QUERY_VALUE
#define KEY_QUERY_VALUE 1
#endif
#ifndef KEY_READ
#define KEY_READ 0x00020019UL
#endif
static LONG prnOpen, prnQuery, prnInfo, prnDelete;
static const char *prnDriver;
static DWORD prnSub;
static int prnDeletes;
static HKEY prnKey = (HKEY)&prnSub;
typedef DWORD REGSAM;
#define ERROR_NO_MORE_ITEMS 259
typedef struct FX_NODE {
    const char *instance;
    const char *hardware;
    const char *driver;
    int present;
    int classPresent;
} FX_NODE;
static FX_NODE netNodes[] = {
    { "0000", "RDCUCM\\TBNET", "Net\\0001", 0, 0 },
    { "0001", "RDCUCM\\OTHER,rdcucm\\tbnet", "Net\\0002", 0, 0 },
    { "0002", "RDCUCM\\TBNET_OTHER", "Net\\0003", 0, 0 },
    { "0003", "RDCUCM\\TBNET", "Net\\0004", 0, 0 }
};
static int netBranch, cmValue, mwValue, mwExists, failNetClass, cmDriverGone;
static int cmSecondValue, failNetSet, failMwSet, pfwRemovals;
static int failSecondRead, failMwRead, failMwOpen, ignoreMwSet, failCmDelete;
static int failReadAfterHostedCleanup;
static HKEY enumRoot = (HKEY)&enumRoot;
static HKEY enumPci = (HKEY)&enumPci;
static HKEY enumCm = (HKEY)&enumCm;
static DWORD cmSecondType;
static HKEY nativeNetClass = (HKEY)&nativeNetClass;
static const char *nativeNetDriver;
static int failNativeClass, failNativeNode;
static const char *cmImage, *cmLoader;
static const char *inUse;
static HKEY netBranchKey = (HKEY)&netBranch;
static HKEY cmNodeKey = (HKEY)&cmPresent;
static HKEY cmDriverKey = (HKEY)&cmValue;
static HKEY cmSecondNodeKey = (HKEY)&cmSecondNodeKey;
static HKEY cmSecondDriverKey = (HKEY)&cmSecondValue;
static HKEY mwKey = (HKEY)&mwValue;

#include "test_inst_net_w95_registry.h"

static LONG fx_enum_key(HKEY parent, DWORD index, char *name, DWORD *len,
                        void *r, void *cls, void *size, void *time)
{
    int i;
    const char *entry = NULL;

    (void)r; (void)cls; (void)size; (void)time;

    if (parent != netBranchKey) {
        if (parent == enumRoot && cmPresent && index == 0) entry = "PCI";
        if (protoFixture && parent == enumRoot && index == (DWORD)(cmPresent != 0))
            entry = "RDCUCM";
        if (protoFixture && parent == enumRoot && index == (DWORD)(cmPresent != 0) + 1)
            entry = "Network";
        if (rootNetPresent && parent == enumRoot && index == (DWORD)(cmPresent != 0) + 2)
            entry = "Root";
        if (parent == enumRootDevices && index == 0) entry = "Net";
        if (parent == enumRootNet && index == 0) entry = "0000";
        if (parent == enumNetwork && index < 2) entry = index == 0 ? "MSTCP" : "VREDIR";
        if (parent == enumMstcp || parent == enumVredir) {
            for (i = 0; i < sizeof(protocols) / sizeof(protocols[0]); i++) {
                if (protocols[i].present &&
                    (i == 2 ? enumVredir : enumMstcp) == parent && index-- == 0) {
                    entry = strchr(protocols[i].binding, '\\') + 1;
                    break;
                }
            }
        }
        if (parent == enumRdcu && index == 0) entry = "TBNET";
        if (parent == enumPci && index == 0) entry = "CM";
        if (parent == enumCm && index < (DWORD)cmPresent)
            entry = index == 0 ? "0" : "1";
        if (entry == NULL) return ERROR_NO_MORE_ITEMS;
        *len = (DWORD)strlen(entry);
        strcpy(name, entry);
        return ERROR_SUCCESS;
    }
    for (i = 0; i < sizeof(netNodes) / sizeof(netNodes[0]); i++) {
        if (netNodes[i].present && index-- == 0) {
            *len = (DWORD)strlen(netNodes[i].instance);
            strcpy(name, netNodes[i].instance);
            return ERROR_SUCCESS;
        }
    }
    return ERROR_NO_MORE_ITEMS;
}

static int delete_file(const char *path)
{
    if (inUse != NULL && strcmp(path, inUse) == 0) {
        attrError = ERROR_ACCESS_DENIED;
        return 0;
    }
    if (read_only(path)) return 0;
    return fx_delete(path);
}
#undef DeleteFileA
#define DeleteFileA delete_file
#define RegEnumKeyExA fx_enum_key
#define RegEnumValueA fx_enum_binding

static LONG fx_reg_open(HKEY h, const char *k, DWORD z, DWORD a, HKEY *out)
{
    int i;
    (void)z; (void)a;
    if (h == HKEY_LOCAL_MACHINE && inst_eq(k, inst_wwdm_key(WWDM_SYS_95))) {
        if (wwdmKey != WWDM_PRESENT) return ERROR_FILE_NOT_FOUND;
        *out = wwdmHandle;
        return ERROR_SUCCESS;
    }
    if (inst_eq(k, "Bindings") && h != HKEY_LOCAL_MACHINE) {
        if (protoFixture && h == &netNodes[3]) {
            *out = adapterBindings;
            return ERROR_SUCCESS;
        }
        if (protoFixture && h == cmNodeKey) {
            *out = otherBindings;
            return ERROR_SUCCESS;
        }
        return ERROR_FILE_NOT_FOUND;
    }
    if (h == enumRoot && inst_eq(k, "RDCUCM") && protoFixture) {
        *out = enumRdcu;
        return ERROR_SUCCESS;
    }
    if (h == enumRoot && inst_eq(k, "Network") && protoFixture) {
        *out = enumNetwork;
        return ERROR_SUCCESS;
    }
    if (h == enumRoot && inst_eq(k, "Root") && rootNetPresent) {
        *out = enumRootDevices;
        return ERROR_SUCCESS;
    }
    if (h == enumRootDevices && inst_eq(k, "Net")) {
        *out = enumRootNet;
        return ERROR_SUCCESS;
    }
    if (h == enumRootNet && inst_eq(k, "0000")) {
        *out = rootNetNode;
        return rootNetOpenError;
    }
    if (h == enumNetwork && (inst_eq(k, "MSTCP") || inst_eq(k, "VREDIR"))) {
        *out = inst_eq(k, "MSTCP") ? enumMstcp : enumVredir;
        return ERROR_SUCCESS;
    }
    if (h == enumMstcp || h == enumVredir) {
        for (i = 0; i < sizeof(protocols) / sizeof(protocols[0]); i++) {
            if (protocols[i].present && (i == 2 ? enumVredir : enumMstcp) == h &&
                inst_eq(k, strchr(protocols[i].binding, '\\') + 1)) {
                *out = &protocols[i];
                return ERROR_SUCCESS;
            }
        }
        return ERROR_FILE_NOT_FOUND;
    }
    if (h == enumRdcu && inst_eq(k, "TBNET")) {
        *out = netBranchKey;
        return netBranch ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
    }
    if (h == HKEY_LOCAL_MACHINE && inst_starts(k, "Enum\\Network\\")) {
        int p = fx_protocol(k + sizeof("Enum\\Network\\") - 1);

        if (p < 0 || !protocols[p].present) return ERROR_FILE_NOT_FOUND;
        *out = &protocols[p];
        return ERROR_SUCCESS;
    }
    if (h == netBranchKey) {
        for (i = 0; i < sizeof(netNodes) / sizeof(netNodes[0]); i++) {
            if (netNodes[i].present && strcmp(k, netNodes[i].instance) == 0) {
                *out = &netNodes[i];
                return ERROR_SUCCESS;
            }
        }
        return ERROR_FILE_NOT_FOUND;
    }
    if (h == HKEY_LOCAL_MACHINE && strcmp(k, "Enum\\RDCUCM\\TBNET") == 0) {
        *out = netBranchKey;
        return netBranch ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
    }
    if (h == HKEY_LOCAL_MACHINE && strcmp(k, INST_MW_KEY) == 0) {
        *out = mwKey;
        if (failMwOpen) return ERROR_ACCESS_DENIED;
        return (mwValue || mwExists) ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
    }
    if (h == HKEY_LOCAL_MACHINE && inst_eq(k, "Enum")) {
        *out = enumRoot;
        return ERROR_SUCCESS;
    }
    if (h == enumRoot && inst_eq(k, "PCI")) {
        *out = enumPci;
        return ERROR_SUCCESS;
    }
    if (h == enumPci && inst_eq(k, "CM")) {
        *out = enumCm;
        return ERROR_SUCCESS;
    }
    if (h == enumCm && inst_eq(k, "0")) {
        *out = cmNodeKey;
        return ERROR_SUCCESS;
    }
    if (h == enumCm && inst_eq(k, "1")) {
        *out = cmSecondNodeKey;
        return ERROR_SUCCESS;
    }
    if (cmPresent && h == HKEY_LOCAL_MACHINE) {
        if (strcmp(k, "Enum\\PCI\\CM\\0") == 0) {
            *out = cmNodeKey;
            return ERROR_SUCCESS;
        }
        if (cmPresent == 2 && strcmp(k, "Enum\\PCI\\CM\\1") == 0) {
            *out = cmSecondNodeKey;
            return ERROR_SUCCESS;
        }
        if (cmPresent == 2 && strcmp(k, INST_CLASS_ROOT_9X "\\System\\0002") == 0) {
            *out = cmSecondDriverKey;
            return ERROR_SUCCESS;
        }
        if (strcmp(k, INST_CLASS_ROOT_9X "\\System\\0001") == 0) {
            *out = cmDriverKey;
            return cmDriverGone ? ERROR_FILE_NOT_FOUND : ERROR_SUCCESS;
        }
    }
    if (h == HKEY_LOCAL_MACHINE && rootNetPresent &&
        inst_eq(k, INST_CLASS_ROOT_9X "\\NetTrans\\0007")) {
        *out = &protocols[0].classPresent;
        return protocols[0].classPresent ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
    }
    if (h == HKEY_LOCAL_MACHINE && inst_starts(k, INST_CLASS_ROOT_9X "\\Net\\")) {
        if (netNodes[3].classPresent && inst_eq(k, INST_CLASS_ROOT_9X "\\Net\\0004")) {
            *out = nativeNetClass;
            return ERROR_SUCCESS;
        }
        return ERROR_FILE_NOT_FOUND;
    }
    CHECK(h == HKEY_LOCAL_MACHINE && strcmp(k, W95_PRN_KEY) == 0,
          "only the monitor key is opened");
    if (prnOpen == ERROR_SUCCESS) *out = prnKey;
    return prnOpen;
}
static LONG fx_reg_query(HKEY k, const char *n, DWORD *r, DWORD *type, BYTE *b, DWORD *size)
{
    DWORD need;
    const char *value = NULL;
    int i;
    (void)r;
    if (k == wwdmHandle) {
        if (!inst_eq(n, "StaticVxD") || staticVxd == NULL) return ERROR_FILE_NOT_FOUND;
        need = (DWORD)strlen(staticVxd) + 1;
        if (*size < need) return ERROR_MORE_DATA;
        *type = staticVxdType;
        *size = need;
        memcpy(b, staticVxd, need);
        return ERROR_SUCCESS;
    }
    for (i = 0; i < sizeof(protocols) / sizeof(protocols[0]); i++) {
        if (k == &protocols[i] && inst_eq(n, "Driver")) value = protocols[i].driver;
    }
    if (k == rootNetNode && inst_eq(n, "Driver")) {
        if (rootNetDriverError != ERROR_SUCCESS) return rootNetDriverError;
        value = "nettrans\\0007";
    }
    if ((k == mwKey || k == cmDriverKey || k == cmSecondDriverKey) &&
        inst_eq(n, "RdcUsbCmNet")) {
        DWORD v = (DWORD)*(int *)k;

        if ((k == cmSecondDriverKey && failSecondRead) || (k == mwKey && failMwRead))
            return ERROR_ACCESS_DENIED;
        if (!v && (k == mwKey ? !mwExists : cmPresent != 2))
            return ERROR_FILE_NOT_FOUND;
        if (*size < sizeof(v)) return ERROR_MORE_DATA;
        *type = k == cmSecondDriverKey ? cmSecondType : REG_DWORD;
        *size = sizeof(v);
        memcpy(b, &v, sizeof(v));
        return ERROR_SUCCESS;
    }
    if (k == &protocols[1] && value != NULL && failProtocolDriver) {
        return ERROR_ACCESS_DENIED;
    }
    if (k == prnKey) {
        CHECK(strcmp(n, "Driver") == 0, "only the monitor Driver value is read");
        if (prnQuery != ERROR_SUCCESS) return prnQuery;
        value = prnDriver;
    } else if (k == nativeNetClass) {
        if (inst_eq(n, "DevLoader")) value = "*ndis";
        if (inst_eq(n, "DeviceVxDs")) value = nativeNetDriver;
    } else if (k == cmSecondNodeKey && strcmp(n, "Driver") == 0) {
        value = "System\\0002";
    } else if (k == cmNodeKey && strcmp(n, "Driver") == 0) {
        value = "System\\0001";
    } else if (k == cmSecondDriverKey) {
        if (strcmp(n, "NTMPDriver") == 0) value = "rdcucm.sys";
    } else if (k == cmDriverKey) {
        if (strcmp(n, "NTMPDriver") == 0) value = cmImage;
        if (strcmp(n, "DevLoader") == 0) value = cmLoader;
    } else {
        for (i = 0; i < sizeof(netNodes) / sizeof(netNodes[0]); i++) {
            if (k == &netNodes[i]) {
                if (strcmp(n, "HardwareID") == 0) value = netNodes[i].hardware;
                if (strcmp(n, "Driver") == 0) value = netNodes[i].driver;
                break;
            }
        }
    }
    if (value == NULL) return ERROR_FILE_NOT_FOUND;
    need = (DWORD)strlen(value) + 1;
    if (type != NULL) *type = REG_SZ;
    if (*size < need) { *size = need; return ERROR_MORE_DATA; }
    memcpy(b, value, need);
    *size = need;
    return ERROR_SUCCESS;
}
static LONG fx_reg_info(HKEY k, char *c, DWORD *cl, DWORD *r, DWORD *sub, DWORD *ms,
                        DWORD *mc, DWORD *v, DWORD *mv, DWORD *mvl, DWORD *sd, void *ft)
{
    (void)c; (void)cl; (void)r; (void)ms; (void)mc; (void)v; (void)mv; (void)mvl;
    (void)sd; (void)ft;
    if (k == mwKey) {
        *sub = 0;
        *v = 1;
        return ERROR_SUCCESS;
    }
    CHECK(k == prnKey, "only the monitor key is counted");
    if (prnInfo != ERROR_SUCCESS) return prnInfo;
    *sub = prnSub;
    return ERROR_SUCCESS;
}
static LONG fx_reg_delete(HKEY h, const char *k)
{
    int i;

    if (h == HKEY_LOCAL_MACHINE && protoFixture) {
        LONG result = fx_delete_protocol_key(k);
        if (result != ERROR_PATH_NOT_FOUND) return result;
    }
    if (h == HKEY_LOCAL_MACHINE &&
        inst_eq(k, "System\\CurrentControlSet\\Services\\WDMHOST\\Drivers\\rdcunet")) {
        if (failReadAfterHostedCleanup) failSecondRead = 1;
        return ERROR_FILE_NOT_FOUND;
    }
    for (i = 0; i < sizeof(netNodes) / sizeof(netNodes[0]); i++) {
        char path[INST_DRIVER_PATH_CHARS];

        if (h == netBranchKey && strcmp(k, netNodes[i].instance) == 0) {
            if (!netNodes[i].present) return ERROR_FILE_NOT_FOUND;
            if (i == 3 && failNativeNode) return ERROR_ACCESS_DENIED;
            netNodes[i].present = 0;
            return ERROR_SUCCESS;
        }
        inst_driver_key_path(path, sizeof(path), 0, netNodes[i].driver);
        if (h == HKEY_LOCAL_MACHINE && strcmp(k, path) == 0) {
            if (!netNodes[i].classPresent) return ERROR_FILE_NOT_FOUND;
            if ((i == 0 && failNetClass) || (i == 3 && failNativeClass))
                return ERROR_ACCESS_DENIED;
            netNodes[i].classPresent = 0;
            return ERROR_SUCCESS;
        }
    }
    CHECK(h == HKEY_LOCAL_MACHINE && strcmp(k, W95_PRN_KEY) == 0 && prnSub == 0 &&
          prnOpen == ERROR_SUCCESS, "only a monitor key without subkeys is deleted");
    prnDeletes++;
    if (prnDelete == ERROR_FILE_NOT_FOUND) prnOpen = ERROR_FILE_NOT_FOUND;
    if (prnDelete != ERROR_SUCCESS) return prnDelete;
    prnOpen = ERROR_FILE_NOT_FOUND;
    return ERROR_SUCCESS;
}
static LONG fx_reg_close(HKEY k) { (void)k; return ERROR_SUCCESS; }
#define RegOpenKeyExA fx_reg_open
#define RegQueryValueExA fx_reg_query
#define RegQueryInfoKeyA fx_reg_info
#define RegDeleteKeyA fx_reg_delete
#define RegCloseKey fx_reg_close
static LONG fx_reg_delval(HKEY k, const char *name)
{
    int *value = (int *)k;

    if ((k == cmDriverKey || k == cmSecondDriverKey || k == mwKey) &&
        strcmp(name, "RdcUsbCmNet") == 0 && (*value || (k == mwKey && mwExists))) {
        if (k != mwKey && failCmDelete) return ERROR_ACCESS_DENIED;
        if (k == mwKey) mwExists = 0;
        *value = 0;
        return ERROR_SUCCESS;
    }
    return ERROR_FILE_NOT_FOUND;
}
#define RegDeleteValueA fx_reg_delval
static LONG fx_net_create(HKEY parent, const char *path, DWORD reserved,
                          char *cls, DWORD opts, DWORD access, void *sa,
                          HKEY *key, DWORD *disp)
{
    (void)reserved; (void)cls; (void)opts; (void)access; (void)sa; (void)disp;
    CHECK(parent == HKEY_LOCAL_MACHINE && inst_eq(path, INST_MW_KEY),
          "save the native network value machine-wide");
    *key = mwKey;
    return ERROR_SUCCESS;
}
static LONG fx_net_set(HKEY key, const char *name, DWORD reserved, DWORD type,
                       const BYTE *data, DWORD size)
{
    DWORD value;

    (void)reserved;
    CHECK((key == mwKey || key == cmDriverKey || key == cmSecondDriverKey) &&
          inst_eq(name, "RdcUsbCmNet") && type == REG_DWORD &&
          size == sizeof(value), "write the network DWORD");
    memcpy(&value, data, sizeof(value));
    if (key != mwKey) {
        CHECK(value == 0 && *(int *)key > 0, "only opt out enabled CM keys");
        if (key == cmSecondDriverKey && failNetSet) return ERROR_ACCESS_DENIED;
        if (key == cmSecondDriverKey) cmSecondType = REG_DWORD;
    } else {
        if (failMwSet) return ERROR_ACCESS_DENIED;
        if (ignoreMwSet) return ERROR_SUCCESS;
        mwExists = 1;
    }
    *(int *)key = (int)value;
    return ERROR_SUCCESS;
}
#define RegCreateKeyExA fx_net_create
#define RegSetValueExA fx_net_set
static int net_binding_used(HKEY parent, const char *binding);
static DWORD fx_wwdm_attrs(const char *path)
{
    attrError = ERROR_FILE_NOT_FOUND;
    return file_state(path) == 1 ? FILE_ATTRIBUTE_NORMAL : 0xFFFFFFFFUL;
}
#undef GetFileAttributesA
#define GetFileAttributesA fx_wwdm_attrs
#define REG_EXPAND_SZ WWDM_REG_EXPAND_SZ
#include "ext_wwdmw_body.h"
#undef GetFileAttributesA
#define GetFileAttributesA fx_attrs

static DWORD fx_full_path(const char *dir, DWORD cap, char *full, char **base)
{
    (void)base;
    inst_copy(full, dir, cap);
    return strlen(dir);
}
#define GetFullPathNameA fx_full_path

static UINT fx_system(char *path, UINT cap)
{
    inst_copy(path, "C:\\WIN\\SYSTEM", cap);
    return strlen(path);
}
#define GetSystemDirectoryA fx_system

static int fx_hid_rmdir(const char *dir)
{
    size_t len = strlen(dir);
    int i;

    for (i = 0; i < fileCount; i++) {
        if (files[i].state && _strnicmp(dir, files[i].path, len) == 0 &&
            files[i].path[len] == '\\') return 0;
    }
    hidFoldersRemoved++;
    return fx_rmdir(dir);
}
#undef RemoveDirectoryA
#define RemoveDirectoryA fx_hid_rmdir

#include "ext_w95w_body.h"
static void prn_registered(void) { prnOpen = ERROR_SUCCESS; prnDriver = "rdcuprmn.dll"; }

static void reset(void)
{
    int i;
    for (i = 0; i < INST_SETS; i++) { setOn[i] = 1; setPick[i] = -1; }
    prnFake = prnRegisters = 0;
    cmPresent = cmValue = mwValue = mwExists = netBranch = failNetClass = nCtl = 0;
    cmSecondValue = failNetSet = failMwSet = pfwRemovals = 0;
    cmSecondType = REG_DWORD;
    failSecondRead = failMwRead = failMwOpen = ignoreMwSet = failCmDelete = 0;
    failReadAfterHostedCleanup = 0;
    nativeNetDriver = "rdcun95.sys";
    failNativeClass = failNativeNode = 0;
    protoFixture = failProtoClass = failProtoNode = failBindingQuery = 0;
    failProtocolDriver = rootNetPresent = 0;
    rootNetOpenError = rootNetDriverError = ERROR_SUCCESS;
    netThere = cmThere = cmInclude = pfwPresent = pfwMailbox = 0;
    pfwMode = INST_VSD_INACTIVE;
    memset(&cmBox, 0, sizeof(cmBox));
    memset(&nativeNet, 0, sizeof(nativeNet));
    inUse = NULL;
    cmDriverGone = 0;
    cmImage = "rdcucm.sys";
    cmLoader = "*WDMKIT";
    for (i = 0; i < sizeof(netNodes) / sizeof(netNodes[0]); i++) {
        netNodes[i].present = netNodes[i].classPresent = 0;
    }
    fx_reset(); memset(&rec, 0, sizeof(rec)); memset(&options, 0, sizeof(options));
    prnOpen = ERROR_FILE_NOT_FOUND; prnQuery = prnInfo = prnDelete = ERROR_SUCCESS;
    prnDriver = NULL; prnSub = 0; prnDeletes = 0;
    recUnread = recFiles = recMoveFails = recMoveNoBytes = 0; recMoveFailFrom = recSwapPath = NULL;
    bound = helperCalls = changed = wrongLoader = 0;
    staticVxd = lateHidHash = NULL;
    fxAlias[0] = NULL;
    failSaveAt = 0;
    staticVxdType = REG_SZ;
    hidFoldersRemoved = 0;
    wwdmKey = WWDM_ABSENT;
    nInfNew = failRename = failHidMove = hidMoveHeld = confirmed = question = 0;
    ctlState = 1; record[0] = 0; helperVerdict = INST_DI_V_INSTALLED;
    failMidi = audioAvailable = audioSelected = 0;
    strcpy(root, "C:\\PKG"); strcpy(winDir, "C:\\WIN");
    answers[0] = "1"; answers[1] = "USB\\VID_0403&PID_6001\\1-0000:00:05.0-1";
}
static void controller_registry_read(void)
{
    W95_CTL c;
    int classOnly;

    reset();
    memset(&c, 0, sizeof(c));
    strcpy(c.Id, "PCI\\CM\\0");
    cmPresent = 1;
    cmImage = ".sys";
    cmLoader = "*WDMKIT";
    CHECK_EQ(real_ctl_read(&c, &classOnly), 1, "read the controller driver key");
    CHECK(strcmp(c.DevLoader, "*WDMKIT") == 0, "DevLoader read from the driver key");
    CHECK(strcmp(c.Service, ".sys") == 0, "a leading dot stays in Service");

    cmDriverGone = 1;
    CHECK_EQ(real_ctl_read(&c, &classOnly), 1, "reread the same controller after its driver key is gone");
    CHECK(c.Facts.KeyGone, "the devnode still names the missing driver key");
    CHECK(c.DevLoader[0] == '\0' && c.Service[0] == '\0', "the reread clears the stale driver names");
}

static int pfwCode, pfwCalls;
static int pfwUsb, pfwUsbMode;      /* a USB run: its VxD step's mode */
static int pfwUsbOnly;              /* and whether it decodes alone  */
static int pfw_run(int mode, int needMailbox, int decodeOnly)
{
    if (needMailbox) {
        CHECK_EQ(mode, INST_VSD_SELECTED, "native networking selects the VxD");
        CHECK(mwValue == 0 && !file_state("C:\\WIN\\SYSTEM\\rdcun95.sys"),
              "the VxD runs before the network files and setting are published");
        pfwCalls++;
        return pfwCode;
    }
    if (pfwUsb) {
        pfwUsbMode = mode;
        pfwUsbOnly = decodeOnly;
        return pfwCode;
    }
    if (mode == INST_VSD_DESELECTED && cmPresent == 2) {
        CHECK(mwValue == 0 && cmValue == 0 && cmSecondValue == 0,
              "the VxD is removed after both CM keys and the machine-wide key are off");
        pfwRemovals++;
        return INST_EXIT_DONE;
    }
    CHECK_EQ(mode, INST_VSD_UNINSTALL, "the hosted uninstall dispatches the VxD removal");
    CHECK(!needMailbox, "uninstall needs no mailbox");
    return INST_EXIT_DONE;
}

/* Where the package holds each file for Windows 95 (maintainers: "95\ and
 * nt3-4\ (Recommended)"), written out here and not by the table: the core
 * files in 95\, the audio and MIDI files in USBDRV\audio\95\ and
 * USBDRV\midi\95\. */
static const char audio_folder[] = "C:\\PKG\\95";

static void at95(char *path, size_t cap, const char *name)
{
    static const char *const audio[] = {"rdcuaud.sys", "rdcuau95.inf"};
    static const char *const midi[] = {"rdcumidi.sys", "rdcumd95.inf"};
    const char *dir = "C:\\PKG\\95";
    int i;

    for (i = 0; i < 2; i++) {
        if (strcmp(name, audio[i]) == 0) dir = "C:\\PKG\\USBDRV\\audio\\95";
        if (strcmp(name, midi[i]) == 0) dir = "C:\\PKG\\USBDRV\\midi\\95";
    }
    join(path, cap, dir, name);
}
static const char wave_image[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuaud.sys";
static const char midi_image[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumidi.sys";
static const char wave_inf[] = "C:\\WIN\\INF\\OTHER\\rdcuau95.inf";
static const char midi_inf[] = "C:\\WIN\\INF\\OTHER\\rdcumd95.inf";
static const char copy_inf[] = "C:\\WIN\\INF\\OEM1.INF";
static const char kit_drv[] = "C:\\WIN\\SYSTEM\\WDMWAV16.DRV";
static const char kit_inf[] = "C:\\WIN\\INF\\OTHER\\WDMWAV16.INF";

static FX_FILE *audio_source(int i)
{
    static const char *const content[] = {"wave image", "midi image",
                                         "wave INF", "midi INF"};
    char path[W95_PATH];
    char hash[65];

    at95(path, sizeof(path), audioName[i]);
    inst_sha256((const unsigned char *)content[i], strlen(content[i]), hash);
    return fx_add(path, hash);
}

static void audio_nt_only(void)
{
    static const char *const present[] = {
        W95_INF_XHCI, "rdcuxhci.sys", W95_INF_EHCI, "rdcuehci.sys",
        W95_PAGE, W95_USBD_SRC
    };
    /* The NT audio and MIDI set, in the class folders for nt3-4: not read
     * by Windows 95. */
    static const char *const ntOnly[] = {
        "C:\\PKG\\USBDRV\\audio\\nt3-4\\rdcuauwn.inf",
        "C:\\PKG\\USBDRV\\audio\\nt3-4\\rdcuaud.sys",
        "C:\\PKG\\USBDRV\\midi\\nt3-4\\rdcumdwn.inf",
        "C:\\PKG\\USBDRV\\midi\\nt3-4\\rdcumidi.sys"
    };
    char path[W95_PATH];
    unsigned int i;
    reset();
    for (i = 0; i < sizeof(present) / sizeof(present[0]); i++) {
        join(path, sizeof(path), audio_folder, present[i]);
        fx_add(path, "fixture file");
    }
    for (i = 0; i < sizeof(ntOnly) / sizeof(ntOnly[0]); i++) {
        fx_add(ntOnly[i], "fixture file");
    }
    CHECK(package_read(0), "Windows 95 accepts a package with only NT audio");
    options.TbNet = 1;
    CHECK(!package_read(0) && !writes, "/tbnet rejects a package without the Windows 95 pair");
    options.TbNet = 0;
    options.NoTbNet = 1;
    options.List = 1;
    CHECK(package_read(0) && !writes, "/list /notbnet accepts absent media without writes");
    options.NoTbNet = options.List = 0;
    CHECK(package_read(0), "the same package is usable without a network switch");
    for (i = 0; i < sizeof(clsInfThere) / sizeof(clsInfThere[0]); i++) {
        CHECK(!clsInfThere[i], "NT audio does not enter the Windows 95 class list");
    }
    CHECK(audio_read() && !audioAvailable && !audioSelected,
          "Windows 95 does not offer the NT set");
    CHECK(audio_ask() && !asked && !writes, "NT audio triggers no question or writes");
}

static void audio_cases(void)
{
    const char *const installed[] = {wave_image, midi_image, wave_inf, midi_inf};
    char hash[65];
    int mask;
    int i;

    for (mask = 0; mask < 16; mask++) {
        reset();
        for (i = 0; i < W95_AUDIO_FILES; i++) {
            if (mask & (1 << i)) audio_source(i);
        }
        CHECK_EQ(audio_read(), mask == 0 || mask == 15,
                 "audio95 accepts only an absent or complete payload");
        CHECK_EQ(audioAvailable, mask == 15, "offer only for a complete set");
        CHECK(!audioSelected, "audio defaults off");
    }

    for (i = 0; i < W95_AUDIO_FILES; i++) audio_source(i);
    audio_source(2)->state = -1;
    CHECK(!audio_read(), "unreadable INF refuses the set");
    audio_source(2);

    options.Yes = 1;
    CHECK(audio_read() && audio_ask(), "unattended default");
    CHECK(!audioSelected && !asked, "/yes stays unchecked");
    options.Audio = 1;
    CHECK(audio_read() && audio_ask() && audioSelected && !asked,
          "/audio selects without asking");
    options.Audio = options.Yes = 0;
    options.NoAudio = 1;
    CHECK(audio_read() && audio_ask() && !audioSelected && !asked,
          "/noaudio skips without asking");
    options.NoAudio = 0;
    answers[0] = "";
    CHECK(audio_ask() && !audioSelected, "Enter leaves audio unchecked");
    asked = 0;
    answers[0] = "?";
    answers[1] = "y";
    CHECK(audio_ask() && audioSelected && asked == 2,
          "interactive choice retries an invalid answer");
    cancelAsk = 1;
    CHECK(!audio_ask(), "interactive cancel stops the run");

    fx_add(wave_inf, audioHash[2]);
    CHECK(!audio_record() && !rec.SumCount, "unrecorded INF blocks replacement");
    fx_file(wave_inf)->state = 0;
    fx_add(wave_image, audioHash[0]);
    CHECK(!audio_record() && !rec.SumCount,
          "same bytes alone do not grant ownership of an existing image");
    fx_delete(wave_image);
    fx_add("C:\\WIN\\INF\\OTHER\\rdcuau95.RD~", "foreign");
    CHECK(!audio_record() && !rec.SumCount, "foreign recovery file blocks install");
    fx_delete("C:\\WIN\\INF\\OTHER\\rdcuau95.RD~");
    fx_add(audioSrc[2], "different");
    CHECK(!audio_record() && !rec.SumCount, "source changed since plan");
    audio_source(2);

    CHECK(audio_record() && record_write(), "record all four hashes before writes");
    CHECK_EQ(rec.SumCount, 4, "exact audio ownership entries");
    failMidi = 1;
    CHECK(!audio_install(), "second image failure is reported");
    CHECK_EQ(file_state(wave_image), 1, "first image can be recovered on retry");
    CHECK(!file_state(wave_inf) && !file_state(midi_inf),
          "no hardware INF is exposed before both images are placed");
    CHECK_EQ(record_read(0), 1, "retry reads the original saved intent");
    failMidi = 0;
    CHECK(audio_record() && record_write() && audio_install(), "retry stages the set");
    for (i = 0; i < W95_AUDIO_FILES; i++) {
        CHECK(file_hash(installed[i], hash, NULL) &&
              inst_w95_rec_ours_as(&rec, audioName[i], hash),
              "installed path holds the recorded image or INF");
    }
    fx_add(copy_inf, audioHash[2]);
    fx_add(wave_image, "foreign");
    fx_add(kit_drv, "kit driver");
    fx_add(kit_inf, "kit INF");
    fx_add("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumidi.RD~", audioHash[1]);
    options.Yes = 1;
    CHECK_EQ(inst_w95_uninstall(), INST_EXIT_DONE, "uninstall recorded set");
    CHECK_EQ(file_state(wave_image), 1, "changed image kept");
    CHECK(!file_state(midi_image) && !file_state(wave_inf) &&
          !file_state(midi_inf) && !file_state(copy_inf),
          "owned images and both INF locations are cleaned");
    CHECK(!file_state("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumidi.RD~"),
          "owned recovery image cleaned");
    CHECK(file_state(kit_drv) && file_state(kit_inf), "external kit files kept");

    for (i = 0; i < 2; i++) {
        reset();
        strcpy(record, i ? "damaged" : "");
        options.Yes = 1;
        fx_add(wave_image, "old image");
        fx_add(wave_inf, "old INF");
        CHECK_EQ(inst_w95_uninstall(), INST_EXIT_DONE, "legacy removal with lost record");
        CHECK(file_state(wave_image) && file_state(wave_inf),
              "no audio ownership inferred from filename");
        CHECK(strstr(output, "USB audio and MIDI files are left in place.") != NULL,
              "Windows 95 fallback explains audio retention");
    }
}

static void audio_retry(void)
{
    static const char temp[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuaud.RD$";
    static const char backup[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuaud.RD~";
    char oldHash[65];
    int i;

    reset();
    for (i = 0; i < W95_AUDIO_FILES; i++) audio_source(i);
    CHECK(audio_read() && audio_record() && record_write(),
          "record precedes the first copy");
    failCopy = 1;
    CHECK(!audio_install() && !file_state(temp), "failed copy cleans its temporary file");
    failCopy = 0; badCopy = 1;
    CHECK(!audio_install() && !file_state(wave_image) && !file_state(temp),
          "changed bytes are never published");
    badCopy = 0; failRename = 1;
    CHECK(!audio_install() && !file_state(temp), "failed rename cleans its temporary file");
    failRename = 0;
    CHECK(audio_install(), "retry succeeds");

    strcpy(oldHash, audioHash[0]);
    fx_add(copy_inf, audioHash[2]);
    fx_add(audioSrc[0], "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA");
    fx_add(audioSrc[2], "BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB");
    CHECK(audio_read() && audio_record() && record_write(), "record update");
    fx_add(backup, oldHash);
    fx_add(temp, audioHash[0]);
    fx_file(wave_image)->state = 0;
    CHECK(record_read(0), "read interrupted update record");
    sums_prune();
    CHECK(inst_w95_rec_ours_as(&rec, audioName[0], oldHash) &&
          inst_w95_rec_ours_as(&rec, audioName[0], audioHash[0]), "keep both recovery hashes");
    options.NoAudio = 1;
    CHECK(audio_read() && audio_ask() && !audioSelected &&
          file_state(backup) && file_state(copy_inf), "skipping update preserves owned files");
    options.NoAudio = 0;
    nInfNew = 0;
    CHECK(audio_record() && record_write() && audio_install(), "resume interrupted update");
    remove_older_infs();
    CHECK(!file_state(copy_inf), "updated INF retires an older SetupX copy");
}

static void base_package(void)
{
    static const char *const required[] = {
        W95_INF_XHCI, "rdcuxhci.sys", W95_INF_EHCI, "rdcuehci.sys",
        W95_PAGE, W95_USBD_SRC
    };
    char path[W95_PATH], hash[65];
    unsigned int i;

    for (i = 0; i < sizeof(required) / sizeof(required[0]); i++) {
        at95(path, sizeof(path), required[i]);
        inst_sha256((const unsigned char *)required[i], strlen(required[i]), hash);
        fx_add(path, hash);
    }
}

static void audio_route(void)
{
    static const char *const destinations[] = {
        wave_image, midi_image, wave_inf, midi_inf
    };
    static char cleanIni[] = "[386Enh]\r\n";
    char hash[65], oldHash[65];
    FX_FILE *f;
    unsigned int i;

    reset();
    /* An audio-only choice, with an already usable usbd.sys. */
    base_package();
    f = fx_add("C:\\WIN\\SYSTEM.INI", "clean INI");
    f->bytes = cleanIni;
    f->size = strlen(cleanIni);
    fx_add("C:\\WIN\\SYSTEM32\\DRIVERS\\" W95_USBD_NAME, "installed usbd");
    for (i = 0; i < W95_AUDIO_FILES; i++) audio_source(i);

    CHECK_EQ(inst_w95_read(), -1, "the route reads the complete audio package");
    answers[0] = "no";
    CHECK_EQ(inst_w95_ask(), INST_EXIT_DONE, "declining audio ends the route");
    CHECK(asked == 1 && question == INST_Q_NTAUDIO && !confirmed,
          "decline asks only the audio question");
    CHECK(strstr(output, "nothing is changed.") != NULL,
          "the audio decline explains the no-op");
    CHECK(!saved && !writes && !changed, "the skipped route leaves no writes");
    for (i = 0; i < W95_AUDIO_FILES; i++) {
        CHECK(!file_state(destinations[i]), "the skipped route leaves no audio files");
    }

    inst_sha256((const unsigned char *)"old INF", 7, oldHash);
    fx_add(copy_inf, oldHash);
    CHECK(inst_w95_rec_sum(&rec, audioName[2], oldHash) && record_write(),
          "an earlier SetupX copy has recorded ownership");
    CHECK_EQ(inst_w95_read(), -1, "read the package for the selected route");
    asked = 0;
    answers[0] = "yes";
    CHECK_EQ(inst_w95_ask(), -1, "accepting audio continues to the run");
    CHECK(asked == 1 && question == INST_Q_NTAUDIO && confirmed == 1,
          "the route asks and confirms the audio selection");
    failMidi = 1;
    CHECK_EQ(inst_w95_run(), INST_EXIT_FAILED, "the route reports a failed audio copy");
    CHECK(file_state(wave_image) && !file_state(midi_image) &&
          !file_state(wave_inf) && !file_state(midi_inf) && file_state(copy_inf),
          "failed audio staging keeps the earlier INF copy and publishes no new INF");
    CHECK(record_read(0) && inst_w95_rec_ours_as(&rec, audioName[0], audioHash[0]),
          "the interrupted run retains ownership of the first image");

    failMidi = 0;
    CHECK_EQ(inst_w95_read(), -1, "read the package again for retry");
    asked = 0;
    CHECK_EQ(inst_w95_ask(), -1, "confirm the retry");
    CHECK_EQ(inst_w95_run(), INST_EXIT_RESTART, "the audio-only route requests a restart");
    CHECK(record_read(0), "the route leaves a readable ownership record");
    for (i = 0; i < W95_AUDIO_FILES; i++) {
        CHECK(file_hash(destinations[i], hash, NULL) &&
              _stricmp(hash, audioHash[i]) == 0 &&
              inst_w95_rec_ours_as(&rec, audioName[i], hash),
              "the route installs and records each exact audio file");
    }
    CHECK(!file_state(copy_inf), "the route retires the earlier SetupX copy");
    options.Yes = 1;
    CHECK_EQ(inst_w95_uninstall(), INST_EXIT_DONE, "uninstall the route's saved files");
    for (i = 0; i < W95_AUDIO_FILES; i++) {
        CHECK(!file_state(destinations[i]), "uninstall takes the recorded audio file");
    }
}

static void hosted_receipt_uninstall(void)
{
    static const char image[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\libusb0.sys";
    static const char inf[] = "C:\\WIN\\INF\\OTHER\\rdculib.inf";
    static const char page[] = "C:\\WIN\\SYSTEM\\rdcupg.dll";
    char hash[65];
    char foreign[65];
    int i;

    inst_sha256((const unsigned char *)"owned", 5, hash);
    inst_sha256((const unsigned char *)"foreign", 7, foreign);
    for (i = 0; i < 4; i++) {
        reset();
        bound = 1;
        wrongLoader = i == 2;
        fx_add(image, i == 1 ? foreign : hash);
        fx_add(inf, hash);
        fx_add(page, i == 1 ? foreign : hash);
        CHECK(inst_w95_rec_ctl(&rec, hosted_id) &&
              inst_w95_rec_sum(&rec, "libusb0.sys", hash) &&
              inst_w95_rec_sum(&rec, "rdculib.inf", hash) &&
              (i == 2 || inst_w95_rec_sum(&rec, "rdcupg.dll", hash)) &&
              record_write(), "seed the earlier hosted receipts");
        if (i == 3) strcpy(record, "broken");
        options.Yes = 1;
        helperVerdict = INST_DI_V_REMOVED;
        CHECK_EQ(inst_w95_uninstall(), INST_EXIT_DONE,
                 "uninstall reads the earlier hosted receipts");
        CHECK_EQ(helperCalls, i == 0 ? 1 : 0,
                 "only the unchanged recorded binding is removed");
        CHECK_EQ(file_state(image), i == 1 || i == 3 ? 1 : 0,
                 "changed or unrecorded hosted image is kept");
        CHECK_EQ(file_state(page), i == 0 ? 0 : 1,
                 "only the unchanged recorded page provider is removed");
        CHECK_EQ(file_state(inf), i == 3 ? 1 : 0,
                 "only the recorded hosted INF is removed");
    }
}

/* Design record 0290: the VxD with a USB controller driver, without the
 * Thunderbolt support. */
static void usb_vxd_mode(void)
{
    static const int modes[] = { INST_VSD_NONE, INST_VSD_UNINSTALL,
                                 INST_VSD_SELECTED, INST_VSD_DESELECTED };
    static const int kinds[] = { INST_PFW_SYS_NONE, INST_PFW_SYS_ALWAYS,
                                 INST_PFW_SYS_SEEN, INST_PFW_SYS_FILTER,
                                 INST_PFW_SYS_GONE };
    int i;

    CHECK_EQ(inst_pfw_usb_mode(INST_VSD_INACTIVE, INST_PFW_SYS_9X, 1, 0, 1),
             INST_VSD_SELECTED, "a USB driver in the run places the VxD");
    CHECK_EQ(inst_pfw_usb_mode(INST_VSD_INACTIVE, INST_PFW_SYS_9X, 0, 0, 1),
             INST_VSD_INACTIVE, "not where the package lacks it");
    CHECK_EQ(inst_pfw_usb_mode(INST_VSD_INACTIVE, INST_PFW_SYS_9X, 1, 1, 1),
             INST_VSD_DESELECTED, "/nordcupfw leaves it out and removes it");
    CHECK_EQ(inst_pfw_usb_mode(INST_VSD_INACTIVE, INST_PFW_SYS_9X, 1, 0, 0),
             INST_VSD_INACTIVE, "not in a run with no USB driver");
    for (i = 0; i < (int)(sizeof(modes) / sizeof(modes[0])); i++) {
        CHECK_EQ(inst_pfw_usb_mode(modes[i], INST_PFW_SYS_9X, 1, 0, 1), modes[i],
                 "a decided mode stays: the box unticked, an uninstall");
    }
    for (i = 0; i < (int)(sizeof(kinds) / sizeof(kinds[0])); i++) {
        CHECK_EQ(inst_pfw_usb_mode(INST_VSD_INACTIVE, kinds[i], 1, 0, 1),
                 INST_VSD_INACTIVE, "Windows 2000 and later as before");
    }

    reset();
    pfwPresent = 1;
    nCtl = 2;
    memset(ctls, 0, 2 * sizeof(ctls[0]));
    ctls[0].Ctrl.Type = W95_T_CM;
    ctls[0].Install = 1;
    ctls[1].Ctrl.Type = STK_T_EHCI;
    CHECK_EQ(pfw_run_mode95(), INST_VSD_INACTIVE,
             "a Thunderbolt controller is no USB controller, and the USB one is left alone");
    ctls[1].Install = 1;
    CHECK_EQ(pfw_run_mode95(), INST_VSD_SELECTED, "a USB controller installed now");
    ctls[1].Install = 0;
    ctls[1].Ctrl.Owner = STK_O_OURS;
    CHECK_EQ(pfw_run_mode95(), INST_VSD_SELECTED, "a USB controller installed before");
    ctls[0].Install = 0;
    CHECK_EQ(pfw_decode_only95(), 1, "for USB alone, only the decode pass runs");
    ctls[0].Ctrl.Owner = STK_O_OURS;
    CHECK_EQ(pfw_decode_only95(), 0, "the Thunderbolt driver there already: every pass");
    ctls[0].Ctrl.Owner = 0;
    fx_add("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcucm.sys", "cm");
    CHECK_EQ(pfw_decode_only95(), 0, "its driver file alone there: every pass");
    delete_file("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcucm.sys");
    CHECK_EQ(pfw_decode_only95(), 1, "and gone again");
    pfwMode = INST_VSD_SELECTED;
    CHECK_EQ(pfw_decode_only95(), 0, "with the Thunderbolt support: every pass");
    pfwMode = INST_VSD_INACTIVE;
    options.NoPfw = 1;
    CHECK_EQ(pfw_run_mode95(), INST_VSD_DESELECTED, "/nordcupfw on Windows 95");
    CHECK_EQ(pfw_decode_only95(), 0, "nothing placed, nothing said");
    output[0] = '\0';
    pfw_plan();
    CHECK(strstr(output, "RDCUPFW") == NULL, "only /list names the VxD");
    options.List = 1;
    planned = gbAny = 0;
    clsInfThere[0] = clsInfThere[1] = 0;
    pfw_plan();
    CHECK(strstr(output, "RDCUPFW") == NULL,
          "/list promises nothing where the run would change nothing");
    planned = 1;
    pfw_plan();
    CHECK(strstr(output, "RDCUPFW.VXD would not be installed (/nordcupfw)") != NULL,
          "/list names what /nordcupfw does");
    output[0] = '\0';
    options.NoPfw = 0;
    pfw_plan();
    CHECK(strstr(output, "RDCUPFW.VXD would be installed") != NULL,
          "/list names the VxD's install");
    planned = 0;
    options.List = 0;
    options.NoPfw = 1;
    CHECK_EQ(pfwMode, INST_VSD_INACTIVE, "the plan's own mode does not change");
}

static void usb_vxd_run(void)
{
    int no;

    for (no = 0; no < 3; no++) {
        reset();
        options.Yes = 1;
        options.NoPfw = no == 1;
        base_package();
        CHECK(package_read(0), "read the package without Thunderbolt media");
        pfwPresent = 1;
        usbdHow = W95_USBD_KEEP;
        if (no != 2) {
            nCtl = 1;
            memset(&ctls[0], 0, sizeof(ctls[0]));
            ctls[0].Ctrl.Type = STK_T_EHCI;
            ctls[0].Ctrl.State = STK_S_SERVED;
            ctls[0].Ctrl.Owner = STK_O_OURS;
        }
        pfwUsb = 1;
        pfwUsbMode = -1;
        pfwCode = INST_EXIT_RESTART;
        CHECK_EQ(inst_w95_run(), no == 2 ? INST_EXIT_DONE : INST_EXIT_RESTART,
                 "a USB run's exit code follows the VxD's");
        CHECK_EQ(pfwUsbMode, no == 0 ? INST_VSD_SELECTED :
                             no == 1 ? INST_VSD_DESELECTED : -1,
                 "the run places the VxD with a USB controller, /nordcupfw removes it");
        CHECK_EQ(no == 0 && pfwUsbOnly, no == 0, "and hands on that it decodes alone");
        CHECK_EQ(pfwMode, INST_VSD_INACTIVE, "the Thunderbolt box's mode is not touched");
        pfwUsb = 0;
    }
}

static void native_net_install(void)
{
    char hash[65];

    reset();
    options.Yes = 1;
    netThere = cmThere = 1;
    options.TbNet = 1;
    CHECK_EQ(inst_w95_plan_out(), INST_EXIT_REFUSED, "/tbnet alone is refused at the plan");
    CHECK_EQ(inst_w95_ask(), INST_EXIT_REFUSED, "/tbnet refuses a CM that is only carried");
    CHECK(!nativeNet.Value && !nativeNet.Write && !mwExists,
          "refusing networking without a CM leaves the value alone");

    options.Thunderbolt = 1;
    options.NoPfw = 1;
    pfwPresent = 1;
    CHECK_EQ(inst_w95_plan_out(), INST_EXIT_REFUSED,
             "/thunderbolt /tbnet /nordcupfw is refused at the plan");
    CHECK_EQ(inst_w95_ask(), INST_EXIT_REFUSED,
             "/thunderbolt /tbnet /nordcupfw is refused before confirmation");
    CHECK(strstr(output, "/nordcupfw cannot be used") && !confirmed &&
          !saved && !writes && !changed && !mwExists,
          "a conflicting VxD switch is explained without writes");
    options.NoPfw = 0;
    CHECK_EQ(inst_w95_plan_out(), -1, "plan /thunderbolt /tbnet with no controller");
    CHECK(cmInclude && planned == 0 && nativeNet.Value == 2 && nativeNet.Write,
          "the plan includes the CM files and native networking");
    CHECK_EQ(inst_w95_ask(), -1, "confirm /thunderbolt /tbnet with no controller");
    CHECK(cmInclude && planned == 0 && nativeNet.Value == 2 && nativeNet.Write &&
          confirmed == 1 && !asked && !saved && !writes && !mwExists,
          "an explicit request needs no selection prompt and planning makes no writes");

    options.TbNet = 0;
    CHECK_EQ(inst_w95_plan_out(), -1, "plan /thunderbolt alone with no controller");
    CHECK_EQ(inst_w95_ask(), -1, "confirm staging only the CM files");
    CHECK(cmInclude && !nativeNet.Value && !nativeNet.Write,
          "staging the CM leaves networking off by default");

    options.TbNet = 1;
    cmThere = 0;
    CHECK_EQ(inst_w95_plan_out(), INST_EXIT_REFUSED, "/tbnet still needs CM media or an installed CM");
    cmThere = 1;
    options.Thunderbolt = 0;
    nCtl = 1;
    memset(&ctls[0], 0, sizeof(ctls[0]));
    ctls[0].Ctrl.Type = W95_T_CM;
    ctls[0].Ctrl.State = STK_S_UNREAD;
    options.Thunderbolt = 1;
    CHECK_EQ(inst_w95_plan_out(), INST_EXIT_REFUSED, "an unread CM is still refused");
    ctls[0].Ctrl.State = STK_S_UNSERVED;
    ctls[0].Model = 1;
    options.Thunderbolt = 0;
    CHECK_EQ(inst_w95_plan_out(), INST_EXIT_REFUSED, "a fresh /tbnet request still needs /thunderbolt");
    options.Thunderbolt = 1;
    CHECK_EQ(inst_w95_plan_out(), -1, "requesting a CM that will be bound allows /tbnet");
    CHECK(ctls[0].Install, "the detected CM controller is selected for binding");

    options.Thunderbolt = 0;
    cmThere = 0;
    ctls[0].Ctrl.State = STK_S_SERVED;
    ctls[0].Ctrl.Owner = STK_O_OURS;
    pfwPresent = 1;
    CHECK_EQ(inst_w95_plan_out(), INST_EXIT_REFUSED,
             "/tbnet with an installed CM also needs a CM in the package");
    cmThere = 1;
    pfwPresent = 0;
    CHECK_EQ(inst_w95_plan_out(), INST_EXIT_REFUSED,
             "/tbnet with an installed CM needs the package VxD");
    CHECK_EQ(inst_w95_ask(), INST_EXIT_REFUSED,
             "missing VxD media is refused before confirmation");
    CHECK(strstr(output, "requires RDCUPFW.VXD from this package") &&
          !saved && !writes && !changed && !mwExists,
          "missing VxD media is explained without writes");
    pfwPresent = 1;
    CHECK_EQ(inst_w95_plan_out(), -1, "/tbnet alone can update an installed CM");
    CHECK_EQ(inst_w95_ask(), -1, "/tbnet with an installed CM can proceed");
    CHECK(cmBox.Ours == 1 && cmInclude && ctls[0].Install &&
          nativeNet.Value == 2 && nativeNet.Write &&
          pfwMode == INST_VSD_SELECTED && pfwMailbox,
          "networking selects the package CM and VxD together");
    options.TbNet = 0;
    net_plan95(-1, &nativeNet);
    CHECK(nativeNet.Enabled && !nativeNet.Value && !nativeNet.Write,
          "/yes leaves networking off by default");
    options.TbNet = 1;
    net_plan95(-1, &nativeNet);
    CHECK(nativeNet.Value == 2 && nativeNet.Write, "/tbnet selects native-client mode");
    inst_sha256((const unsigned char *)"native", 6, hash);
    fx_add("C:\\PKG\\95\\cm\\tbnet\\rdcun95.sys", hash);
    fx_add("C:\\PKG\\95\\cm\\tbnet\\rdcun95.inf", hash);
    failCopy = 1;
    CHECK(!native_net_stage() && !mwValue, "a failed copy leaves the value alone");
    failCopy = 0;
    CHECK(native_net_stage() && !mwValue &&
          file_state("C:\\WIN\\INF\\OTHER\\rdcun95.inf") &&
          file_state("C:\\WIN\\SYSTEM\\rdcun95.sys"), "stage both files before writing");
    CHECK(native_net_commit() && mwValue == 2, "write Windows 95 mode");
    CHECK(inst_w95_rec_parse(record, &rec) && sum_recorded(netInf95) &&
          sum_recorded(netImage95) && inst_w95_rec_has_set(&rec, RETIRED_NET_VALUE),
          "record both native names and the setting");
    options.TbNet = 0;
    net_plan95(-1, &nativeNet);
    CHECK(nativeNet.Value == 2 && !nativeNet.Write, "/yes preserves native mode");
    options.NoTbNet = 1;
    netThere = 0;
    net_plan95(-1, &nativeNet);
    CHECK(!nativeNet.Value && nativeNet.Write && native_net_commit() && !mwValue &&
          file_state("C:\\WIN\\INF\\OTHER\\rdcun95.inf") &&
          file_state("C:\\WIN\\SYSTEM\\rdcun95.sys"),
          "/notbnet without network media writes 0 and leaves the staged files");
}

static void native_net_vxd_run(void)
{
    static const char image[] = "C:\\WIN\\SYSTEM\\rdcun95.sys";
    static char models[] = "[Manufacturer]\r\n%Mfg%=CmModels\r\n"
                           "[CmModels]\r\n%CM%=Cm.Dev,PCI\\VEN_8086&DEV_15BF\r\n";
    char path[W95_PATH], hash[65];
    FX_FILE *inf;

    reset();
    options.Yes = options.TbNet = pfwPresent = 1;
    base_package();
    inst_sha256((const unsigned char *)"native", 6, hash);
    fx_add("C:\\PKG\\95\\cm\\tbnet\\rdcun95.sys", hash);
    fx_add("C:\\PKG\\95\\cm\\tbnet\\rdcun95.inf", hash);
    join(path, sizeof(path), "C:\\PKG", rel95(W95_INF_CM));
    inst_sha256((const unsigned char *)models, strlen(models), hash);
    inf = fx_add(path, hash);
    inf->bytes = models;
    inf->size = strlen(models);
    join(path, sizeof(path), "C:\\PKG", rel95("rdcucm.sys"));
    inst_sha256((const unsigned char *)"CM image", 8, hash);
    fx_add(path, hash);
    CHECK(package_read(0), "read the Windows 95 package with native network and CM media");
    usbdHow = W95_USBD_KEEP;
    nCtl = 1;
    memset(&ctls[0], 0, sizeof(ctls[0]));
    ctls[0].Ctrl.Type = W95_T_CM;
    ctls[0].Ctrl.State = STK_S_SERVED;
    ctls[0].Ctrl.Owner = STK_O_OURS;
    CHECK_EQ(inst_w95_plan_out(), -1, "plan /tbnet with an installed CM");
    CHECK_EQ(inst_w95_ask(), -1, "confirm staging the native VxD and network pair");

    pfwCalls = 0;
    pfwCode = INST_EXIT_FAILED;
    CHECK_EQ(inst_w95_run(), INST_EXIT_FAILED, "report VxD staging failure");
    CHECK(pfwCalls == 1 && !mwExists && !file_state(image),
          "a VxD staging failure leaves the network pair and mode unpublished");
    pfwCode = INST_EXIT_RESTART;
    CHECK_EQ(inst_w95_run(), INST_EXIT_RESTART, "publish after a queued VxD upgrade");
    CHECK(pfwCalls == 2 && mwExists && mwValue == 2 && file_state(image) &&
          file_state("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcucm.sys"),
          "the queued VxD upgrade permits mode 2 and the staged CM and network images");
}

static void native_net_multiple_cm(void)
{
    static char models[] = "[Manufacturer]\r\n%Mfg%=CmModels\r\n"
                           "[CmModels]\r\n%CM%=Cm.Dev,PCI\\VEN_8086&DEV_15BF\r\n";
    char path[W95_PATH];
    char hash[65];
    FX_FILE *inf;
    int i;

    reset();
    base_package();
    inst_sha256((const unsigned char *)models, strlen(models), hash);
    join(path, sizeof(path), "C:\\PKG", rel95(W95_INF_CM));
    inf = fx_add(path, hash);
    inf->bytes = models;
    inf->size = strlen(models);
    inst_sha256((const unsigned char *)"CM image", 8, hash);
    join(path, sizeof(path), "C:\\PKG", rel95("rdcucm.sys"));
    fx_add(path, hash);
    CHECK(package_read(0) && cmThere && !netThere, "read the CM package without network media");
    options.Yes = options.Thunderbolt = options.NoPfw = pfwPresent = 1;
    usbdHow = W95_USBD_KEEP;
    nCtl = cmPresent = 2;
    for (i = 0; i < nCtl; i++) {
        memset(&ctls[i], 0, sizeof(ctls[i]));
        ctls[i].Ctrl.Type = W95_T_CM;
        ctls[i].Ctrl.State = STK_S_SERVED;
        ctls[i].Ctrl.Owner = STK_O_OURS;
    }
    strcpy(ctls[0].Id, "PCI\\CM\\0");
    strcpy(ctls[1].Id, "PCI\\CM\\1");
    CHECK_EQ(inst_w95_plan_out(), -1, "plan removal with two readable off settings");
    failSecondRead = 1;
    CHECK_EQ(inst_w95_plan_out(), INST_EXIT_REFUSED, "refuse an unreadable second CM");
    CHECK_EQ(inst_w95_run(), INST_EXIT_REFUSED, "recheck the second value before setup writes");
    failSecondRead = 0;
    failMwOpen = 1;
    CHECK_EQ(inst_w95_plan_out(), INST_EXIT_REFUSED, "refuse an unreadable machine-wide key");
    failMwOpen = 0;
    mwExists = failMwRead = 1;
    CHECK_EQ(inst_w95_plan_out(), INST_EXIT_REFUSED, "refuse an unreadable machine-wide value");
    CHECK_EQ(inst_w95_run(), INST_EXIT_REFUSED, "recheck the machine-wide value at runtime");
    mwExists = failMwRead = 0;

    nCtl = 1;
    cmSecondValue = 2;
    CHECK_EQ(inst_w95_plan_out(), INST_EXIT_REFUSED,
             "mode 2 in a persistent CM absent from the live list requires the VxD");
    cmSecondType = REG_BINARY;
    CHECK_EQ(inst_w95_ask(), INST_EXIT_REFUSED,
             "the binary form of mode 2 also blocks removal before confirmation");
    CHECK(!confirmed && !mwExists && !changed && !pfwRemovals,
          "refusing removal leaves both CM keys alone");

    options.Defaults = mwExists = 1;
    inst_sha256((const unsigned char *)"native", 6, hash);
    fx_add("C:\\WIN\\INF\\OTHER\\rdcun95.inf", hash);
    CHECK(inst_w95_rec_sum(&rec, netInf95, hash) &&
          inst_w95_rec_set(&rec, RETIRED_NET_VALUE) && record_write(),
          "record the native INF and the machine-wide zero");
    CHECK_EQ(inst_w95_plan_out(), INST_EXIT_REFUSED, "/defaults cannot expose masked mode 2");
    CHECK_EQ(inst_w95_run(), INST_EXIT_REFUSED, "keep the override on refusal");
    CHECK(mwExists && cmSecondValue == 2 && !pfwRemovals,
          "neither the masking zero nor the VxD is removed");

    options.NoTbNet = cmValue = rec.NetSet = 1;
    CHECK(record_write(), "record pending retired-network cleanup alongside the native INF");
    CHECK_EQ(inst_w95_plan_out(), -1, "an explicit opt-out permits planning VxD removal");
    CHECK_EQ(inst_w95_ask(), -1, "confirm the multi-CM opt-out and VxD removal");
    netBranch = failNetClass = 1;
    netNodes[0].present = netNodes[0].classPresent = 1;
    CHECK_EQ(inst_w95_run(), INST_EXIT_REFUSED, "refuse after retired cleanup fails");
    CHECK(mwExists && cmSecondValue == 2 && !pfwRemovals,
          "a cleanup failure preserves the override and VxD");
    failNetClass = 0;
    failNetSet = 1;
    CHECK_EQ(inst_w95_run(), INST_EXIT_REFUSED, "refuse after the persistent CM opt-out fails");
    CHECK(!cmValue && cmSecondValue == 2 && mwExists && !pfwRemovals &&
          strstr(output, "/nordcupfw cannot be used") != NULL,
          "a failed opt-out preserves the machine-wide override and VxD");

    failNetSet = 0;
    failMwSet = 1;
    CHECK_EQ(inst_w95_run(), INST_EXIT_REFUSED, "refuse after the machine-wide opt-out fails");
    CHECK(!cmValue && !cmSecondValue && mwExists && !pfwRemovals,
          "the VxD remains until the machine-wide zero is saved");
    failMwSet = mwExists = 0;
    ignoreMwSet = 1;
    CHECK_EQ(inst_w95_run(), INST_EXIT_REFUSED, "an acknowledged write needs read-back");
    CHECK(!mwExists && !pfwRemovals, "a dropped machine-wide write keeps the VxD");

    ignoreMwSet = 0;
    CHECK_EQ(inst_w95_run(), INST_EXIT_RESTART, "retry the opt-out and remove the VxD");
    CHECK(pfwRemovals == 1 && mwExists && mwValue == 0,
          "successful retry preserves the explicit zero through /defaults");

    options.NoTbNet = 0;
    CHECK_EQ(inst_w95_plan_out(), -1, "plan /defaults with all persistent CM keys off");
    CHECK_EQ(inst_w95_ask(), -1, "confirm removal with no pending network write");
    CHECK_EQ(inst_w95_run(), INST_EXIT_DONE, "remove the VxD after clearing the saved zero");
    CHECK(pfwRemovals == 2 && !mwExists, "all persistent CM keys remain off after /defaults");

    options.Defaults = 0;
    failReadAfterHostedCleanup = 1;
    CHECK_EQ(inst_w95_run(), INST_EXIT_REFUSED, "verify again after cleanup and before removal");
    CHECK(pfwRemovals == 2, "a value that becomes unreadable keeps the VxD");
}

static void native_net_uninstall(void)
{
    static const char image[] = "C:\\WIN\\SYSTEM\\rdcun95.sys";
    char hash[65];

    reset();
    options.Yes = 1;
    netBranch = 1;
    netNodes[2].present = netNodes[2].classPresent = 1;
    netNodes[3].present = netNodes[3].classPresent = 1;
    nativeNetDriver = "other.sys";
    CHECK_EQ(inst_w95_uninstall(), INST_EXIT_DONE, "uninstall with a foreign Net binding");
    CHECK(netNodes[3].present && netNodes[3].classPresent,
          "a different miniport on the same hardware is left alone");

    nativeNetDriver = "rdcun95.sys";
    inst_sha256((const unsigned char *)"native", 6, hash);
    fx_add(image, hash);
    CHECK(inst_w95_rec_sum(&rec, netImage95, hash) && record_write(),
          "record the installed miniport");
    failNativeClass = 1;
    CHECK_EQ(inst_w95_uninstall(), INST_EXIT_FAILED, "report failed native class delete");
    CHECK(netNodes[3].present && netNodes[3].classPresent && file_state(image),
          "the native instance and image are kept while the class key remains");

    failNativeClass = 0;
    failNativeNode = 1;
    CHECK_EQ(inst_w95_uninstall(), INST_EXIT_FAILED, "report failed native node delete");
    CHECK(netNodes[3].present && !netNodes[3].classPresent && file_state(image),
          "the image is kept after a partial registry cleanup");

    failNativeNode = 0;
    CHECK_EQ(inst_w95_uninstall(), INST_EXIT_RESTART, "retry cleans the remaining node");
    CHECK(!netNodes[3].present && !netNodes[3].classPresent && !file_state(image),
          "native instance, class key and image removed");
    CHECK(netNodes[2].present && netNodes[2].classPresent,
          "an unrelated hardware ID keeps both keys");
}

static void retired_net_upgrade(void)
{
    static const char inf[] = "C:\\WIN\\INF\\OTHER\\rdcunetw.inf";
    static const char copy[] = "C:\\WIN\\INF\\OEM1.INF";
    static const char image[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcunet.sys";
    static const char foreign[] = "C:\\WIN\\INF\\OEM2.INF";
    char hash[65], other[65];
    int failed = 0, steps = 0, restart = 0;

    reset();
    inst_sha256((const unsigned char *)"owned", 5, hash);
    inst_sha256((const unsigned char *)"foreign", 7, other);
    fx_add(inf, hash);
    fx_add(copy, hash);
    fx_add(image, hash);
    fx_add(foreign, other);
    rec.NetSet = 1;
    rec.Net = 1;
    CHECK(inst_w95_rec_sum(&rec, retiredNetInf, hash) &&
          inst_w95_rec_sum(&rec, retiredNetImage, hash), "seed the old miniport receipt");
    remove_retired_net(&failed, &steps, &restart);
    CHECK(!failed && !steps && !rec.NetSet && changed && restart &&
          !file_state(inf) && !file_state(copy) && !file_state(image) &&
          file_state(foreign), "upgrade removes the recorded miniport and its INF copies");
}

static void retired_net_registry(void)
{
    int failed = 0, steps = 0, restart = 0;

    reset();
    nCtl = cmPresent = cmValue = mwValue = 1;
    memset(&ctls[0], 0, sizeof(ctls[0]));
    ctls[0].Ctrl.Type = W95_T_CM;
    strcpy(ctls[0].Id, "PCI\\CM\\0");
    CHECK(inst_w95_rec_set(&rec, RETIRED_NET_VALUE), "record the old machine-wide value");
    failCmDelete = 1;
    remove_retired_net(&failed, &steps, &restart);
    CHECK(failed && cmValue == 1 && mwValue == 1 &&
          inst_w95_rec_has_set(&rec, RETIRED_NET_VALUE),
          "a per-key cleanup error preserves the machine-wide override");
    failCmDelete = failed = 0;
    remove_retired_net(&failed, &steps, &restart);
    CHECK(!failed && !steps && restart && changed == 2 && !cmValue && !mwValue &&
          !inst_w95_rec_has_set(&rec, RETIRED_NET_VALUE),
          "retirement deletes both settings and drops the SET row");

    reset();
    failed = steps = restart = 0;
    netBranch = failNetClass = rec.NetSet = 1;
    netNodes[0].present = netNodes[0].classPresent = 1;
    netNodes[1].present = netNodes[1].classPresent = 1;
    netNodes[2].present = netNodes[2].classPresent = 1;
    netNodes[3].present = netNodes[3].classPresent = 1;
    remove_retired_net(&failed, &steps, &restart);
    CHECK(failed == 1 && !steps && restart && rec.NetSet &&
          netNodes[0].present && netNodes[0].classPresent &&
          !netNodes[1].present && !netNodes[1].classPresent,
          "a failed class deletion keeps its instance for retry and other owned entries go");
    CHECK(netNodes[2].present && netNodes[2].classPresent, "a foreign hardware ID keeps both keys");
    CHECK(netNodes[3].present && netNodes[3].classPresent,
          "the native NDIS binding keeps both keys even with an old hosted receipt");

    failNetClass = failed = restart = 0;
    remove_retired_net(&failed, &steps, &restart);
    CHECK(!failed && !steps && restart && !rec.NetSet &&
          !netNodes[0].present && !netNodes[0].classPresent &&
          netNodes[2].present && netNodes[2].classPresent,
          "retry deletes the remaining owned instance and class key only");
}

static void native_net_receipt(void)
{
    char hash[65];
    int failed = 0, steps = 0, restart = 0;

    reset();
    mwValue = 2;
    inst_sha256((const unsigned char *)"native", 6, hash);
    CHECK(inst_w95_rec_sum(&rec, netInf95, hash) &&
          inst_w95_rec_set(&rec, RETIRED_NET_VALUE), "seed the native INF and setting receipts");
    remove_retired_net(&failed, &steps, &restart);
    CHECK(!failed && !steps && !restart && mwValue == 2 &&
          inst_w95_rec_has_set(&rec, RETIRED_NET_VALUE),
          "retirement preserves the native setting when its INF is recorded");
}

static void retired_net_plan_and_steps(void)
{
    static const char image[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcunet.sys";
    char hash[65];
    int failed = 0, steps = 0, restart = 0;

    reset();
    cmThere = pfwPresent = gbAny = 0;
    pfwMode = INST_VSD_INACTIVE;
    options.Yes = 1;
    CHECK_EQ(inst_w95_ask(), INST_EXIT_DONE, "no recorded retirement means no work");
    CHECK(inst_w95_rec_set(&rec, RETIRED_NET_VALUE), "seed an already absent SET value");
    rec.NetSet = 1;
    CHECK_EQ(inst_w95_ask(), -1, "a recorded retirement runs even with no controller work");
    remove_retired_net(&failed, &steps, &restart);
    CHECK(!failed && !steps && !restart && !changed && !rec.NetSet &&
          !inst_w95_rec_has_set(&rec, RETIRED_NET_VALUE),
          "nothing found clears the record without requesting a restart");

    inst_sha256((const unsigned char *)"owned", 5, hash);
    fx_add(image, hash);
    CHECK(inst_w95_rec_sum(&rec, retiredNetImage, hash), "record the old miniport hash");
    inUse = image;
    remove_retired_net(&failed, &steps, &restart);
    CHECK(!failed && steps == 1 && !restart && rec.NetSet && file_state(image),
          "an in-use miniport leaves a step and keeps the NET row for retry");
}

/* Record 0250: the Windows 95 uninstall's monitor plan over the real
 * registry and record reads. */
static const char prnDll95[] = "C:\\WIN\\SYSTEM\\rdcuprmn.dll";

#ifdef INST_PM_KEY
static void printer_monitor_95_plan(void)
{
    struct {
        LONG Open, Query, Info, Delete;
        const char *Driver;
        DWORD Sub;
        int Intent, File, Recorded, Plan, Deleted, Record;
        const char *What;
    } c[] = {
        { 0, 0, 0, 0, "rdcuprmn.dll", 0, 1, 1, 1,
          INST_PM_KEY | INST_PM_DLL | INST_PM_FORGET, 1, 1, "owned key and DLL go" },
        { 0, 0, 0, 0, "rdcuprmn.dll", 1, 1, 1, 1, INST_PM_HELD, 0, 1,
          "subkeys keep the key, the DLL and the record" },
        { 0, 0, 0, 0, "foreign.dll", 0, 1, 1, 1, INST_PM_KEEP, 0, 1,
          "a foreign registration is left, a recorded DLL with its record" },
        { 0, 0, 0, 0, "foreign.dll", 0, 1, 1, 0, INST_PM_KEEP | INST_PM_FORGET, 0, 1,
          "a foreign registration and an unrecorded DLL are left" },
        { 0, 0, 0, ERROR_FILE_NOT_FOUND, "rdcuprmn.dll", 0, 1, 1, 1,
          INST_PM_KEY | INST_PM_DLL | INST_PM_FORGET, 1, 1,
          "a key already gone at deletion is no failure" },
        { 0, ERROR_ACCESS_DENIED, 0, 0, "rdcuprmn.dll", 0, 1, 1, 1, INST_PM_STOP, 0, 1,
          "an unreadable Driver value changes nothing" },
        { 0, 0, ERROR_ACCESS_DENIED, 0, "rdcuprmn.dll", 0, 1, 1, 1, INST_PM_STOP, 0, 1,
          "an unreadable subkey count changes nothing" },
        { ERROR_ACCESS_DENIED, 0, 0, 0, "rdcuprmn.dll", 0, 1, 1, 1, INST_PM_STOP, 0, 1,
          "an unreadable key changes nothing" },
        { 0, 0, 0, 0, "rdcuprmn.dll", 0, 1, 0, 0, INST_PM_KEY | INST_PM_FORGET, 1, 1,
          "the PRN intent proves a registration whose DLL is gone" },
        { 0, 0, 0, 0, "rdcuprmn.dll", 0, 0, 0, 0, INST_PM_KEEP | INST_PM_FORGET, 0, 1,
          "no proof, no DLL: the key is left" },
        { 0, 0, 0, 0, NULL, 0, 1, 1, 1, INST_PM_KEY | INST_PM_DLL | INST_PM_FORGET, 1, 1,
          "a stopped registration with its intent finishes" },
        { 0, 0, 0, 0, "rdcuprmn.dll", 0, 1, 1, 0, INST_PM_KEEP | INST_PM_FORGET, 0, 1,
          "unrecorded DLL bytes are left with the registration" },
        { ERROR_FILE_NOT_FOUND, 0, 0, 0, NULL, 0, 1, 1, 1, INST_PM_DLL | INST_PM_FORGET, 0, 1,
          "a recorded DLL beside no key goes" },
        { ERROR_FILE_NOT_FOUND, 0, 0, 0, NULL, 0, 0, 1, 0, INST_PM_KEEP | INST_PM_FORGET, 0, 1,
          "a foreign DLL beside no key is left" },
        { 0, 0, 0, ERROR_ACCESS_DENIED, "rdcuprmn.dll", 0, 1, 1, 1, INST_PM_STOP, 1, 1,
          "a failed key deletion keeps the DLL" },
        { 0, 0, 0, 0, "rdcuprmn.dll", 0, 1, 1, 1, INST_PM_KEEP | INST_PM_FORGET, 0, 0,
          "the record lost, the package's bytes prove nothing" },
        { 0, 0, 0, 0, "rdcuprmn.dll", 0, 1, 0, 0, INST_PM_KEEP | INST_PM_FORGET, 0, 0,
          "the record lost, no intent proves a registration whose DLL is gone" },
        { 0, 0, 0, 0, "rdcuprmn.dll", 0, 1, 1, 1, INST_PM_STOP, 0, -1,
          "an unreadable record stops beside a key and DLL" },
        { ERROR_FILE_NOT_FOUND, 0, 0, 0, NULL, 0, 1, 0, 0, INST_PM_FORGET, 0, -1,
          "an unreadable record with no monitor is no stop" }
    };
    char hash[65], other[65];
    size_t i;

    inst_sha256((const unsigned char *)"monitor", 7, hash);
    inst_sha256((const unsigned char *)"other", 5, other);
    for (i = 0; i < sizeof(c) / sizeof(c[0]); i++) {
        reset();
        prnOpen = c[i].Open; prnQuery = c[i].Query; prnInfo = c[i].Info;
        prnDelete = c[i].Delete; prnDriver = c[i].Driver; prnSub = c[i].Sub;
        rec.Printer = c[i].Intent;
        recState = c[i].Record;
        if (c[i].File) fx_add(prnDll95, c[i].Recorded ? hash : other);
        CHECK(inst_w95_rec_sum(&rec, "rdcuprmn.dll", hash), "seed the record");
        /* prn_unregister takes only the key; the caller removes the DLL. */
        CHECK(prn_unregister() == c[i].Plan && prnDeletes == c[i].Deleted &&
              (prnOpen == ERROR_SUCCESS) ==
              (c[i].Open == ERROR_SUCCESS && !(c[i].Plan & INST_PM_KEY)) &&
              file_state(prnDll95) == c[i].File, c[i].What);
    }

    /* A recorded rename-aside is restored and planned as the DLL; foreign
     * bytes there are left where they are; one that changes after the plan
     * proved it is not moved. */
    for (i = 0; i < 3; i++) {
        static const char bak[] = "C:\\WIN\\SYSTEM\\rdcuprmn.RD~";
        reset();
        prnOpen = ERROR_SUCCESS;
        prnDriver = "rdcuprmn.dll";
        rec.Printer = 1;
        recState = 1;
        fx_add(bak, i == 1 ? other : hash);
        if (i == 2) {
            hashSwapPath = bak;
            hashSwapTo = other;
        }
        CHECK(inst_w95_rec_sum(&rec, "rdcuprmn.dll", hash), "seed the record");
        CHECK(i == 0 ? prn_unregister() == (INST_PM_KEY | INST_PM_DLL | INST_PM_FORGET) &&
                       file_state(prnDll95) == 1 && file_state(bak) == 0 :
              i == 1 ? prn_unregister() == (INST_PM_KEEP | INST_PM_FORGET) &&
                       file_state(prnDll95) == 0 && file_state(bak) == 1 && prnDeletes == 0 :
                       prn_unregister() == INST_PM_STOP && file_state(prnDll95) == 0 &&
                       file_state(bak) == 1 && prnDeletes == 0,
              i == 0 ? "a recorded rename-aside is restored for removal" :
              i == 1 ? "a foreign rename-aside is left" :
                       "a rename-aside changed after the plan proved it is not moved");
        hashSwapPath = NULL;
    }
}
#endif

/* Through the uninstall's entry point, on any revision of it. */
static void printer_monitor_95_entry(void)
{
    static const char inf[] = "C:\\WIN\\INF\\OTHER\\rdcuprnw.inf";
    char hash[65], other[65];
    int i;

    inst_sha256((const unsigned char *)"monitor", 7, hash);
    inst_sha256((const unsigned char *)"other", 5, other);

    /* A foreign registration beside the recorded DLL: the uninstall finishes
     * and keeps the record; once the foreign key is gone, the next uninstall
     * removes the DLL by the record. */
    reset();
    prnOpen = ERROR_SUCCESS;
    prnDriver = "foreign.dll";
    fx_add(prnDll95, hash);
    CHECK(inst_w95_rec_sum(&rec, "rdcuprmn.dll", hash) && record_write(),
          "seed the monitor's record");
    options.Yes = 1;
    CHECK_EQ(inst_w95_uninstall(), INST_EXIT_DONE,
             "a foreign monitor does not fail the uninstall");
    CHECK(file_state(prnDll95) == 1 && prnDeletes == 0 &&
          strstr(output, "is kept for the next uninstall") != NULL,
          "the recorded DLL beside a foreign registration keeps the record");
    prnOpen = ERROR_FILE_NOT_FOUND;
    output[0] = '\0';
    options.Yes = 1;
    CHECK_EQ(inst_w95_uninstall(), INST_EXIT_DONE, "the second uninstall finishes");
    CHECK(file_state(prnDll95) == 0, "the second uninstall removes the recorded DLL");

    /* A foreign monitor and foreign bytes stay; the uninstall finishes. */
    reset();
    prnOpen = ERROR_SUCCESS;
    prnDriver = "foreign.dll";
    fx_add(prnDll95, other);
    CHECK(inst_w95_rec_sum(&rec, "rdcuprmn.dll", hash) && record_write(),
          "seed a record without the monitor's bytes");
    options.Yes = 1;
    CHECK_EQ(inst_w95_uninstall(), INST_EXIT_DONE,
             "a foreign monitor with foreign bytes does not fail the uninstall");
    CHECK(file_state(prnDll95) == 1 && prnDeletes == 0,
          "a foreign monitor and its DLL are preserved");

    /* An unreadable Driver value: nothing changes, not even a controller. */
    reset();
    bound = 1;
    prnOpen = ERROR_SUCCESS;
    prnQuery = ERROR_ACCESS_DENIED;
    fx_add(prnDll95, hash);
    CHECK(inst_w95_rec_ctl(&rec, hosted_id) &&
          inst_w95_rec_sum(&rec, "rdcuprmn.dll", hash) && record_write(),
          "seed a controller and the monitor");
    options.Yes = 1;
    helperVerdict = INST_DI_V_REMOVED;
    CHECK(inst_w95_uninstall() != INST_EXIT_DONE && helperCalls == 0 && changed == 0 &&
          prnDeletes == 0 && file_state(prnDll95) == 1 && bound,
          "an unreadable monitor reading stops the uninstall before any change");

    /* An unreadable install record beside a monitor: nothing changes. */
    reset();
    recUnread = 1;
    prnOpen = ERROR_SUCCESS;
    prnDriver = "rdcuprmn.dll";
    fx_add(prnDll95, hash);
    fx_add(inf, hash);
    options.Yes = 1;
    CHECK(inst_w95_uninstall() != INST_EXIT_DONE && prnDeletes == 0 && changed == 0 &&
          file_state(prnDll95) == 1 && file_state(inf) == 1,
          "an unreadable record beside a monitor stops the uninstall before any change");

    /* Only the rename-aside of a stopped replacement is left, the record
     * unreadable: it is a reading too, and nothing changes. */
    reset();
    recUnread = 1;
    fx_add("C:\\WIN\\SYSTEM\\rdcuprmn.RD~", hash);
    fx_add(inf, hash);
    options.Yes = 1;
    CHECK(inst_w95_uninstall() != INST_EXIT_DONE && changed == 0 &&
          file_state("C:\\WIN\\SYSTEM\\rdcuprmn.RD~") == 1 && file_state(inf) == 1,
          "an unreadable record beside a rename-aside stops the uninstall");

    /* A record a stopped write left as RDCUW95.TMP is read where it is
     * while planning; an unreadable monitor stops before it is taken up,
     * and with the monitor gone the uninstall takes it up after the
     * confirmation. */
    for (i = 0; i < 7; i++) {
        static char text[W95_REC_BYTES], earlier[W95_REC_BYTES];
        static const char tmp[] = "C:\\WIN\\RDCUW95.TMP";
        static const char bakPath[] = "C:\\WIN\\RDCUW95.BAK";
        static const char recPath[] = "C:\\WIN\\RDCUW95.REC";
        FX_FILE *f;
        reset();
        recFiles = 1;
        if (i == 0) {
            prnOpen = ERROR_SUCCESS;
            prnQuery = ERROR_ACCESS_DENIED;
            fx_add(prnDll95, hash);
        }
        CHECK(inst_w95_rec_sum(&rec, "rdcuprmn.dll", hash) &&
              inst_w95_rec_text(&rec, text, sizeof(text)), "write the record text");
        f = fx_add(tmp, hash);
        f->bytes = text;
        f->size = (unsigned long)strlen(text);
        if (i == 3 || i == 5) {
            /* An earlier, different record beside it, or for i 5 the text
             * the RE$ file holds once planning has read it. */
            CHECK(inst_w95_rec_sum(&rec, "rdcuprmn.dll", other) &&
                  inst_w95_rec_text(&rec, earlier, sizeof(earlier)), "write the earlier record");
            if (i == 3) {
                f = fx_add(bakPath, other);
                f->bytes = earlier;
                f->size = (unsigned long)strlen(earlier);
                recMoveFailFrom = tmp;
            } else {
                recSwapPath = tmp;
                recSwapTo = earlier;
            }
        }
        if (i == 6) {
            /* The same record with its line endings changed after planning. */
            char *s = text, *d = earlier;
            for (; *s; s++) {
                if (*s != '\r') *d++ = *s;
            }
            *d = '\0';
            if (strcmp(text, earlier) == 0) {
                for (s = text, d = earlier; *s; s++) {
                    if (*s == '\n') *d++ = '\r';
                    *d++ = *s;
                }
                *d = '\0';
            }
            recSwapPath = tmp;
            recSwapTo = earlier;
        }
        options.Yes = 1;
        recMoveFails = i == 2;
        recMoveNoBytes = i == 4;
        if (i == 0) {
            CHECK(inst_w95_uninstall() != INST_EXIT_DONE && changed == 0 &&
                  file_state(tmp) == 1 && file_state(recPath) == 0,
                  "an unreadable monitor stops before the stopped record is taken up");
        } else if (i == 1) {
            CHECK(inst_w95_uninstall() == INST_EXIT_DONE && file_state(tmp) == 0 &&
                  strstr(output, "record taken up from") != NULL,
                  "the stopped record is taken up after the confirmation");
        } else if (i == 2) {
            CHECK(inst_w95_uninstall() == INST_EXIT_FAILED && changed == 0 &&
                  file_state(tmp) == 1 && file_state(recPath) == 0 &&
                  strstr(output, "could not be taken up") != NULL,
                  "a record that cannot be taken up stops the uninstall unchanged");
        } else if (i == 3) {
            CHECK(inst_w95_uninstall() == INST_EXIT_FAILED && changed == 0 &&
                  file_state(tmp) == 1 && file_state(bakPath) == 1 &&
                  file_state(recPath) == 0,
                  "a failed take-up never falls back to an earlier record");
        } else if (i == 4) {
            CHECK(inst_w95_uninstall() == INST_EXIT_DONE && file_state(tmp) == 0 &&
                  strstr(output, "record taken up from") != NULL,
                  "a done take-up is not undone by a failed read of the new name");
        } else {
            CHECK(inst_w95_uninstall() == INST_EXIT_FAILED && changed == 0 &&
                  file_state(tmp) == 1 && file_state(recPath) == 0,
                  i == 5 ? "a record file changed since planning is not taken up" :
                           "a record file whose line endings changed is not taken up");
        }
    }

    /* A key with subkeys keeps the record for the next uninstall. */
    reset();
    prnOpen = ERROR_SUCCESS;
    prnDriver = "rdcuprmn.dll";
    prnSub = 1;
    rec.Printer = 1;
    fx_add(prnDll95, hash);
    CHECK(inst_w95_rec_sum(&rec, "rdcuprmn.dll", hash) && record_write(),
          "seed the owned monitor's record");
    options.Yes = 1;
    CHECK(inst_w95_uninstall() != INST_EXIT_DONE && file_state(prnDll95) == 1 &&
          prnDeletes == 0 && strstr(output, "is kept for the next uninstall") != NULL,
          "subkeys keep the key, the DLL and the record");
}

#include "test_inst_net_w95.h"
#include "test_inst_net_w95_cleanup.h"

static void serial_port_95_ownership(void)
{
    static const char source[] = "C:\\PKG\\USBDRV\\serial\\95\\rdcusrpd.vxd";
    static const char path[] = "C:\\WIN\\SYSTEM\\rdcusrpd.vxd";
    static const char hash[] = "1111111111111111111111111111111111111111111111111111111111111111";
    static const char other[] = "2222222222222222222222222222222222222222222222222222222222222222";
    char at[W95_PATH];
    int restart = 0;

    reset();
    inst_copy(serialPortSrc, source, sizeof(serialPortSrc));
    fx_add(source, hash);
    CHECK(serial_port_ready(&restart, at, hash) && !restart, "an empty SYSTEM accepts the serial VxD");
    fx_add(path, other);
    CHECK(!serial_port_ready(&restart, at, hash), "a foreign VxD blocks publication of the serial INF");
    CHECK(inst_w95_rec_sum(&rec, serialPortName, other) &&
          serial_port_ready(&restart, at, hash) && restart, "a recorded old VxD can be replaced");
}

static void serial_port_95_update(void)
{
    static const char vxd[] = "C:\\WIN\\SYSTEM\\rdcusrpd.vxd";
    static const char inf[] = "C:\\WIN\\INF\\OTHER\\rdcuserw.inf";
    static const char alias[] = "C:\\WIN\\INF\\OTHER\\RETROD~4.INF";
    static const char sys[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuser.sys";
    char from[W95_PATH], current[65], previous[65];
    const char *notice;
    int i, result;

    inst_sha256((const unsigned char *)"new", 3, current);
    inst_sha256((const unsigned char *)"old", 3, previous);
    for (i = 0; i < 5; ++i) {
        reset();
        base_package();
        src95(from, sizeof(from), "rdcuserw.inf");
        fx_add(from, current);
        src95(from, sizeof(from), "rdcuser.sys");
        fx_add(from, current);
        src95(from, sizeof(from), "rdcusrpd.vxd");
        fx_add(from, current);
        if (i != 0) {
            fx_add(inf, previous);
            fx_add(alias, previous);
            fx_add(sys, previous);
            CHECK(inst_w95_rec_sum(&rec, "rdcuserw.inf", previous) &&
                  inst_w95_rec_sum(&rec, "rdcuser.sys", previous), "record the 0.1.9.0 serial pair");
        }
        if (i >= 2) fx_add(vxd, previous)->state = i == 4 ? -1 : 1;
        if (i == 2) CHECK(inst_w95_rec_sum(&rec, serialPortName, previous), "record an owned VxD");
        if (i != 0) CHECK(record_write(), "save the previous Windows 95 install");
        CHECK(package_read(0), "read the complete Windows 95 serial media");
        usbdHow = W95_USBD_KEEP;
        options.Yes = 1;
        result = inst_w95_run();
        notice = strstr(output, INST_SERIAL_FOREIGN);
        if (i < 3) {
            CHECK(result == INST_EXIT_RESTART && notice == NULL &&
                  fx_file(inf) && inst_eq(fx_file(inf)->sha, current) &&
                  fx_file(sys) && inst_eq(fx_file(sys)->sha, current) &&
                  fx_file(vxd) && inst_eq(fx_file(vxd)->sha, current) &&
                  (i == 0 || file_state(alias) == 1),
                  "an absent or owned VxD permits the serial update and INF refresh");
            CHECK(inst_w95_uninstall() != INST_EXIT_FAILED &&
                  !file_state(inf) && !file_state(sys) && !file_state(vxd) &&
                  !file_state(alias),
                  "uninstall removes the serial media from the updated installation");
        } else {
            CHECK(strstr(output, "C:\\WIN\\SYSTEM\\rdcusrpd.vxd from another installation") != NULL,
                  "the message says where the foreign VxD is");
            CHECK(result == INST_EXIT_STEPS && notice != NULL &&
                  strstr(notice + 1, INST_SERIAL_FOREIGN) == NULL &&
                  inst_eq(fx_file(inf)->sha, previous) &&
                  inst_eq(fx_file(sys)->sha, previous) &&
                  inst_eq(fx_file(vxd)->sha, previous),
                  "foreign or unreadable VxD leaves the entire serial row in place");
        }
    }
}

static int serialScanCalls;
static int setDevices, setDevicesResult = 1;
static int serialScanFails;

/* The names put_file leaves behind a run that was cut. A partial .RD$ stops
 * nothing: put_file writes it again. A foreign .RD~ stops serial alone. */
static void serial_port_95_leftovers(void)
{
    static const char vxd[] = "C:\\WIN\\SYSTEM\\rdcusrpd.vxd";
    static const char part[] = "C:\\WIN\\SYSTEM\\rdcusrpd.RD$";
    static const char aside[] = "C:\\WIN\\SYSTEM\\rdcusrpd.RD~";
    static const char sys[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuser.sys";
    static const char hid[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuhdu.sys";
    static const char *const name[] = { "rdcusrpd.vxd", "rdcuserw.inf", "rdcuser.sys",
        "rdcuhdu.inf", "rdcuhdu.sys", "hidclass.sys" };
    char from[W95_PATH], current[65], previous[65];
    int mode, k, result;

    inst_sha256((const unsigned char *)"new", 3, current);
    inst_sha256((const unsigned char *)"old", 3, previous);
    /* 0 a partial file, 1 an unreadable one, 2 a foreign file set aside,
     * 3 the package's own port driver not readable */
    for (mode = 0; mode < 4; mode++) {
        reset();
        base_package();
        wwdmKey = WWDM_PRESENT;
        staticVxd = "C:\\WIN\\WINWDM\\WINWDM.386";
        fx_add(staticVxd, "WINWDM image");
        for (k = 0; k < 6; k++) {
            src95(from, sizeof(from), name[k]);
            fx_add(from, current);
        }
        fx_add(sys, previous);
        CHECK(inst_w95_rec_sum(&rec, name[2], previous) && record_write(),
              "save the earlier serial image");
        if (mode == 2) {
            fx_add(aside, "another kit's");
        } else {
            fx_add(part, "partial")->state = mode == 1 ? -1 : 1;
        }
        CHECK(package_read(0), "read the Windows 95 media");
        if (mode == 3) fx_file(serialPortSrc)->state = -1;
        usbdHow = W95_USBD_KEEP;
        options.Yes = 1;
        result = inst_w95_run();
        if (mode < 2) {
            CHECK_EQ(result, INST_EXIT_RESTART, "a cut copy does not stop Setup");
            CHECK(fx_file(vxd) != NULL && inst_eq(fx_file(vxd)->sha, current) &&
                  inst_eq(fx_file(sys)->sha, current),
                  "the serial set is installed over a cut copy");
        } else if (mode == 2) {
            CHECK_EQ(result, INST_EXIT_STEPS, "a foreign file leaves a step");
            CHECK(strstr(output, "C:\\WIN\\SYSTEM\\rdcusrpd.RD~ from another installation is "
                                 "present; the serial driver was not updated\n") != NULL,
                  "the message names the foreign file");
            CHECK(inst_eq(fx_file(sys)->sha, previous) && file_state(vxd) == 0 &&
                  file_state(aside) == 1, "serial and the foreign file are left alone");
            CHECK(fx_file(hid) != NULL && inst_eq(fx_file(hid)->sha, current),
                  "the rest is installed");
        } else {
            CHECK(result == INST_EXIT_REFUSED &&
                  strstr(output, "rdcusrpd.vxd could not be read") != NULL,
                  "an unreadable port driver in the package is named");
        }
    }
    reset();
    src95(from, sizeof(from), name[0]);
    fx_add(from, current);
    fx_add(part, "partial");
    saved = 1;
    CHECK(put_file_checked(from, vxd, NULL) && inst_eq(fx_file(vxd)->sha, current) &&
          file_state(part) == 0, "a partial file is written again and renamed");
    /* A copy from a CD is read-only until it is under its own name. */
    fx_add(part, "partial");
    readOnlyPath = part;
    CHECK(put_file_checked(from, vxd, NULL) && inst_eq(fx_file(vxd)->sha, current) &&
          file_state(part) == 0, "a read-only partial file is written again and renamed");
    readOnlyPath = NULL;
    /* Uninstall: with the port driver gone or removed the partial file goes
     * too; beside a foreign port driver it stays. */
    for (mode = 0; mode < 3; mode++) {
        reset();
        options.Yes = 1;
        fx_add(sys, current);
        fx_add(part, "partial");
        if (mode) fx_add(vxd, mode == 1 ? current : "another kit's");
        CHECK(inst_w95_rec_sum(&rec, name[2], current) &&
              inst_w95_rec_sum(&rec, name[0], current) && record_write(),
              "save a serial install record");
        serialScanFails = 0;
        CHECK(inst_w95_uninstall() != INST_EXIT_FAILED &&
              file_state(vxd) == (mode == 2) && file_state(part) == (mode == 2),
              "uninstall removes a partial copy with the port driver");
    }
}

/* A file that cannot be put leaves the earlier image in use. */
static void serial_port_95_failure(void)
{
    static const char inf[] = "C:\\WIN\\INF\\OTHER\\rdcuserw.inf";
    static const char sys[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuser.sys";
    static const char *const name[] = { "rdcusrpd.vxd", "rdcuserw.inf", "rdcuser.sys" };
    char from[W95_PATH], current[65], previous[65];
    int i, k;

    inst_sha256((const unsigned char *)"new", 3, current);
    inst_sha256((const unsigned char *)"old", 3, previous);
    for (i = 0; i < 3; i++) {
        reset();
        base_package();
        for (k = 0; k < 3; k++) {
            src95(from, sizeof(from), name[k]);
            fx_add(from, current);
        }
        fx_add(inf, previous);
        fx_add(sys, previous);
        CHECK(inst_w95_rec_sum(&rec, name[1], previous) &&
              inst_w95_rec_sum(&rec, name[2], previous) && record_write(),
              "save the 0.1.9.0 serial pair");
        CHECK(package_read(0), "read the Windows 95 serial media");
        usbdHow = W95_USBD_KEEP;
        options.Yes = 1;
        failName = name[i];
        CHECK_EQ(inst_w95_run(), INST_EXIT_FAILED, name[i]);
        CHECK(inst_eq(fx_file(sys)->sha, previous), "the earlier serial image stays");
        CHECK(inst_eq(fx_file(inf)->sha, i == 2 ? current : previous),
              "the INF follows the port driver");
        failName = NULL;
    }
}

/* An installation without the serial set, or with the 0.1.9.0 pair, as an
 * earlier release left it with rdc-winwdm 1.5: Setup run again with nothing
 * ticked brings the whole set. */
static void serial_owed_95(void)
{
    static const char *const at[] = { "C:\\WIN\\INF\\OTHER\\rdcuserw.inf",
        "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuser.sys", "C:\\WIN\\SYSTEM\\rdcusrpd.vxd" };
    static const char *const name[] = { "rdcuserw.inf", "rdcuser.sys", "rdcusrpd.vxd" };
    char from[W95_PATH], current[65], previous[65];
    int had, i;

    inst_sha256((const unsigned char *)"new", 3, current);
    inst_sha256((const unsigned char *)"old", 3, previous);
    for (had = 0; had < 2; had++) {
        reset();
        base_package();
        for (i = 0; i < 3; i++) {
            src95(from, sizeof(from), name[i]);
            fx_add(from, current);
            if (had && i < 2) {
                fx_add(at[i], previous);
                CHECK(inst_w95_rec_sum(&rec, name[i], previous), "record the 0.1.9.0 serial pair");
            }
        }
        if (had) CHECK(record_write(), "save the previous Windows 95 install");
        CHECK(package_read(0), "read the Windows 95 media");
        usbdHow = W95_USBD_KEEP;
        options.Yes = 1;
        nCtl = 0;
        CHECK(!serial_owed(), "no controller of ours, no serial work");
        nCtl = 1;
        memset(&ctls[0], 0, sizeof(ctls[0]));
        ctls[0].Ctrl.Owner = STK_O_OURS;
        CHECK(serial_owed(), "the missing serial files are work");
        CHECK_EQ(inst_w95_plan_out(), -1, "the run goes on with nothing ticked");
        CHECK(strstr(output, "The class driver rdcuserw.inf") != NULL &&
              strstr(output, "rdcusrpd.vxd: put in") != NULL, "the plan offers the serial set");
        for (i = 0; i < 3; i++) fx_add(at[i], current);
        CHECK(!serial_owed(), "the whole set in place is no work");
        for (i = 0; i < 3; i++) {
            fx_add(at[i], previous);
            CHECK(serial_owed(), "a serial file of other bytes is work");
            fx_add(at[i], current);
        }
        fx_file(at[2])->state = 0;
        for (i = 0; i < 2; i++) {
            if (had) fx_add(at[i], previous); else fx_file(at[i])->state = 0;
        }
        nCtl = 0;
        CHECK(inst_w95_uninstall() != INST_EXIT_FAILED && !file_state(at[0]) && !file_state(at[1]),
              "uninstall removes the earlier serial pair");
    }
}


static int clears, clearSets, clearResult;
static int clear_refused(const char *inf, int *restart)
{
    (void)restart;
    clears++;
    CHECK(file_state(inf) == 1, "the package's INF is read");
    clearSets |= strstr(inf, "rdcumscw.inf") ? 1 : strstr(inf, "rdcuserw.inf") ? 2 : strstr(inf, "rdcuprnw.inf") ? 4 : 8;
    return clearResult;
}

static int devices_removed(int set, int *restart)
{
    (void)restart;
    if (set != INST_SET_SER) { setDevices++; return setDevicesResult; }
    serialScanCalls++;
    return serialScanFails ? -1 : 1;
}

static void serial_uninstall_scan(void)
{
    static const char sys[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuser.sys";
    static const char vxd[] = "C:\\WIN\\SYSTEM\\rdcusrpd.vxd";
    static const char inf[] = "C:\\WIN\\INF\\rdcuserw.inf";
    static const char otherInf[] = "C:\\WIN\\INF\\OTHER\\rdcuserw.inf";
    static const char alias[] = "C:\\WIN\\INF\\OTHER\\RETROD~4.INF";
    static const char *const receipt[] = { "rdcuserw.inf", "rdcusrpd.vxd" };
    static const char hash[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    char source[W95_PATH];
    int i;

    for (i = 0; i < 2; i++) {
        reset();
        serialScanCalls = 0;
        serialScanFails = 1;
        options.Yes = 1;
        base_package();
        src95(source, sizeof(source), "rdcuserw.inf");
        fx_add(source, hash);
        src95(source, sizeof(source), "rdcuser.sys");
        fx_add(source, hash);
        src95(source, sizeof(source), "rdcusrpd.vxd");
        fx_add(source, hash);
        fx_add(sys, hash);
        fx_add(inf, hash);
        fx_add(otherInf, hash);
        fx_add(alias, hash);
        if (i) fx_add(vxd, hash);
        CHECK(inst_w95_uninstall() == INST_EXIT_DONE && serialScanCalls == 0 &&
              file_state(sys) == i && file_state(inf) == i &&
              file_state(otherInf) == i && file_state(alias) == i && file_state(vxd) == i,
              "by-name uninstall keeps the serial files only with the port VxD");
        CHECK((strstr(output, "are kept with the serial port driver.") != NULL) == i,
              "the by-name uninstall reports keeping the serial files");
        CHECK(sum_recorded("rdcuserw.inf"), "the by-name run read serial sums from media");
    }

    for (i = 0; i < sizeof(receipt) / sizeof(receipt[0]); i++) {
        reset();
        serialScanCalls = 0;
        options.Yes = 1;
        fx_add(sys, hash);
        CHECK(inst_w95_rec_sum(&rec, receipt[i], hash) &&
              inst_w95_rec_sum(&rec, "rdcuser.sys", hash) && record_write(),
              "save a serial install receipt");
        CHECK(inst_w95_uninstall() == INST_EXIT_STEPS && serialScanCalls == 1 &&
              file_state(sys) == 1 && record_read(0) == 1,
              "a serial scan failure leaves the files and receipt for retry");
    }
    serialScanFails = 0;
}

static int first_release_job(int j, const char *id, const char *d, const char *inf,
                             const char *classId, int force, int nocopy,
                             char *detail, size_t cap)
{
    (void)id; (void)d; (void)inf; (void)classId; (void)force; (void)nocopy;
    (void)detail; (void)cap;
    CHECK_EQ(j, INST_DI_INSTALL, "the controller's install job");
    return helperVerdict;
}

/* The first release's box: said at the end of an install that gave a
 * controller this project's driver and asks for the restart, and only there. */
static void first_release_text(void)
{
    static const struct {
        int first, owner, verdict, type, code, said;
        const char *what;
    } row[] = {
        { 1, STK_O_NONE, INST_DI_V_INSTALLED_RESTART, STK_T_XHCI, INST_EXIT_RESTART, 1,
          "the first release's new controller" },
        { 1, STK_O_WINDOWS, INST_DI_V_INSTALLED, STK_T_UHCI, INST_EXIT_DONE, 1,
          "installed with no restart asked by Windows: the run's end asks" },
        { 0, STK_O_NONE, INST_DI_V_INSTALLED_RESTART, STK_T_XHCI, INST_EXIT_RESTART, 0,
          "a later release" },
        { 1, STK_O_OURS, INST_DI_V_INSTALLED_RESTART, STK_T_XHCI, INST_EXIT_RESTART, 0,
          "a controller that was ours before" },
        { 1, STK_O_NONE, INST_DI_V_FAILED, STK_T_XHCI, INST_EXIT_FAILED, 0,
          "a controller not installed" },
    };
    static char cleanIni[] = "[386Enh]\r\n";
    static const char *const words[] = {
        "After the restart, Windows asks for the driver of the USB root hub",
        "\nC:\\WIN\\INF\\OTHER and choose OK."
    };
    const INST_W95_OPS *before = ops;
    INST_W95_OPS own = *ops;
    FX_FILE *f;
    int i, code;

    own.HelperJob = first_release_job;
    for (i = 0; i < sizeof(row) / sizeof(row[0]); i++) {
        reset();
        own.FirstRelease = row[i].first;
        ops = &own;
        base_package();
        f = fx_add("C:\\WIN\\SYSTEM.INI", "clean INI");
        f->bytes = cleanIni;
        f->size = strlen(cleanIni);
        fx_add("C:\\WIN\\SYSTEM32\\DRIVERS\\" W95_USBD_NAME, "installed usbd");
        CHECK_EQ(inst_w95_read(), -1, row[i].what);
        nCtl = 1;
        memset(&ctls[0], 0, sizeof(ctls[0]));
        strcpy(ctls[0].Id, "PCI\\VEN_1B36&DEV_000D\\1");
        ctls[0].Ctrl.Type = row[i].type;
        ctls[0].Ctrl.State = STK_S_UNSERVED;
        ctls[0].Ctrl.Owner = row[i].owner;
        ctls[0].Install = 1;
        helperVerdict = row[i].verdict;
        output[0] = '\0';
        code = inst_w95_run();
        CHECK_EQ(code, row[i].code, row[i].what);
        CHECK((strstr(output, words[0]) != NULL) == row[i].said &&
              (strstr(output, words[1]) != NULL) == row[i].said, row[i].what);
    }
    ops = before;
}

static void hid_package(const char *hash)
{
    char from[W95_PATH];

    base_package();
    src95(from, sizeof(from), "rdcuhdu.inf");
    fx_add(from, hash);
    src95(from, sizeof(from), "rdcuhdu.sys");
    fx_add(from, hash);
    src95(from, sizeof(from), "hidclass.sys");
    fx_add(from, hash);
    CHECK(package_read(0), "read the complete HID package");
    usbdHow = W95_USBD_KEEP;
    options.Yes = 1;
}

#define HID_DEST "D:\\Other Kit\\hidclass.sys"
#define HID_FORMER "E:\\Former Kit\\hidclass.sys"
#define HID_LEGACY "C:\\WIN\\SYSTEM32\\DRIVERS\\hidclass.sys"

static void hid_ready(const char *hash, const char *vxd)
{
    reset();
    hid_package(hash);
    wwdmKey = WWDM_PRESENT;
    staticVxd = vxd;
    fx_add(vxd, "WINWDM image");
}

static int hid_bytes(const char *path, const char *hash)
{
    char actual[65];
    return file_hash(path, actual, NULL) && inst_eq(actual, hash);
}

/* Every state a stop can leave after the HIDN row is saved: the next run
 * finishes it, and an uninstall in its place leaves nothing of Setup's. */
static void hid_stopped_runs(const char *hash, const char *other)
{
    static const char vxd[] = "D:\\Other Kit\\ALT.386";
    static const char temp[] = "D:\\Other Kit\\hidclass.RD$";
    static const char aside[] = "D:\\Other Kit\\hidclass.RD~";
    static const struct { int cur, dest, aside, temp; } row[] = {
        /* cur: 0 none, 1 this path, 2 the former folder. Files: 0 absent,
         * 1 old bytes, 2 new bytes, 3 partial. */
        { 0, 0, 0, 0 }, { 0, 0, 0, 3 }, { 0, 0, 0, 2 }, { 0, 2, 0, 0 },
        { 1, 1, 0, 0 }, { 1, 1, 0, 3 }, { 1, 0, 1, 2 }, { 1, 2, 1, 0 },
        { 1, 2, 0, 0 }, { 2, 0, 0, 2 }, { 2, 2, 0, 0 }
    };
    const char *bytes[4];
    int i, j;

    bytes[0] = NULL; bytes[1] = other; bytes[2] = hash; bytes[3] = "partial";
    for (i = 0; i < sizeof(row) / sizeof(row[0]); i++) for (j = 0; j < 3; j++) {
        hid_ready(hash, vxd);
        if (row[i].cur) {
            strcpy(rec.HidPath, row[i].cur == 1 ? HID_DEST : HID_FORMER);
            strcpy(rec.HidHash, other);
            if (row[i].cur == 2) fx_add(HID_FORMER, other);
        }
        strcpy(rec.HidNextPath, HID_DEST);
        strcpy(rec.HidNextHash, hash);
        CHECK(record_write(), "save the rows of the stopped run");
        if (row[i].dest) fx_add(HID_DEST, bytes[row[i].dest]);
        if (row[i].aside) fx_add(aside, bytes[row[i].aside]);
        if (row[i].temp) fx_add(temp, bytes[row[i].temp]);
        if (j == 1) {
            options.List = 1;
            CHECK(uninstall_plan(0) == INST_EXIT_DONE &&
                  strstr(output, "hidclass.sys (" HID_DEST ")") != NULL,
                  "the uninstall plan names the open publication");
            options.List = 0;
        } else {
            /* 2: WINWDM is gone at the rerun, so only the settling runs. */
            if (j == 2) fx_delete(vxd);
            CHECK(inst_w95_run() == INST_EXIT_DONE, "the next run completes");
            CHECK(record_read(0) == 1 && !rec.HidNextPath[0], "the publication is settled");
            CHECK(file_state(temp) == 0 && file_state(aside) == 0,
                  "nothing is left beside the stand-in");
            if (j == 0) {
                CHECK(hid_bytes(HID_DEST, hash) && file_state(HID_FORMER) == 0 &&
                      inst_eq(rec.HidPath, HID_DEST) && inst_eq(rec.HidHash, hash),
                      "the next run publishes the package and owns it");
            } else if (row[i].cur == 1 && row[i].dest != 2) {
                CHECK(hid_bytes(HID_DEST, other) && inst_eq(rec.HidHash, other),
                      "the old copy is put back without WINWDM's path");
            }
        }
        CHECK(inst_w95_uninstall() == INST_EXIT_DONE, "uninstall after the stop");
        CHECK(file_state(HID_DEST) == 0 && file_state(temp) == 0 &&
              file_state(aside) == 0 && file_state(HID_FORMER) == 0,
              "the uninstall leaves none of Setup's files");
    }

    /* The last save fails: the saved rows still cover the new file. */
    for (i = 1; i <= 2; i++) {
        hid_ready(hash, vxd);
        fx_add(HID_DEST, other);
        strcpy(rec.HidPath, HID_DEST);
        strcpy(rec.HidHash, other);
        CHECK(record_write(), "save the receipt");
        failSaveAt = i;
        CHECK(inst_w95_run() == INST_EXIT_FAILED, "a failed save stops the run");
        failSaveAt = 0;
        CHECK(hid_bytes(HID_DEST, i == 1 ? other : hash), "the stand-in is never missing");
        CHECK(record_read(0) == 1 && (rec.HidNextPath[0] != 0) == (i == 2),
              "the rows on disk name what was published");
        CHECK(inst_w95_uninstall() == INST_EXIT_DONE && file_state(HID_DEST) == 0,
              "the uninstall removes it by those rows");
    }

    /* The former folder's copy is in use. */
    hid_ready(hash, vxd);
    fx_add(HID_FORMER, other);
    strcpy(rec.HidPath, HID_FORMER);
    strcpy(rec.HidHash, other);
    CHECK(record_write(), "save the former receipt");
    inUse = HID_FORMER;
    CHECK(inst_w95_run() == INST_EXIT_STEPS && hid_bytes(HID_DEST, hash) &&
          file_state("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuhdu.sys") == 1,
          "the new folder serves USB HID while the former copy is in use");
    CHECK(record_read(0) == 1 && inst_eq(rec.HidPath, HID_FORMER) &&
          inst_eq(rec.HidNextPath, HID_DEST), "both copies stay recorded");
    inUse = NULL;
    CHECK(inst_w95_run() == INST_EXIT_DONE && file_state(HID_FORMER) == 0 &&
          record_read(0) == 1 && inst_eq(rec.HidPath, HID_DEST) &&
          !rec.HidNextPath[0], "the next run removes the former copy");

    /* One folder by its long and 8.3 names, the stand-in there or not. */
    for (i = 0; i < 3; i++) {
        hid_ready(hash, vxd);
        fxAlias[0] = "D:\\OTHERK~1";
        fxAlias[1] = "D:\\Other Kit";
        if (i) fx_add(HID_DEST, i == 1 ? other : hash);
        strcpy(rec.HidPath, "D:\\OTHERK~1\\hidclass.sys");
        strcpy(rec.HidHash, i == 1 ? other : hash);
        CHECK(record_write(), "save the receipt under the 8.3 name");
        CHECK(inst_w95_run() == INST_EXIT_DONE && hid_bytes(HID_DEST, hash) &&
              record_read(0) == 1 && inst_eq(rec.HidHash, hash),
              "the other name of the live file is not a former copy");
        CHECK(inst_w95_uninstall() == INST_EXIT_DONE && file_state(HID_DEST) == 0,
              "either name removes it at the uninstall");
    }

    /* Files beside the stand-in that no row names. */
    for (i = 0; i < 4; i++) {
        const char *beside = i & 1 ? temp : aside;
        hid_ready(hash, vxd);
        fx_add(beside, i & 2 ? hash : other);
        if (i & 2) {
            fx_add(HID_DEST, other);
            strcpy(rec.HidPath, HID_DEST);
            strcpy(rec.HidHash, other);
            CHECK(record_write(), "save the receipt");
        }
        CHECK(inst_w95_run() == (i & 2 ? INST_EXIT_DONE : INST_EXIT_FAILED),
              "without a receipted copy USB HID is skipped");
        CHECK(hid_bytes(beside, i & 2 ? hash : other) &&
              (i & 2 ? hid_bytes(HID_DEST, other) : file_state(HID_DEST) == 0),
              "a foreign file beside the stand-in is not touched");
        CHECK(inst_w95_uninstall() == INST_EXIT_DONE && file_state(beside) == 1,
              "the uninstall leaves it too");
    }

    /* The earlier package's recovery copies in SYSTEM32\DRIVERS. */
    for (i = 0; i < 4; i++) {
        static const char bak[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\hidclass.RD~";
        static const char tmp[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\hidclass.RD$";
        hid_ready(hash, vxd);
        fx_add(bak, other);
        fx_add(tmp, i == 1 ? "partial" : other);
        if (i == 2) fx_add(HID_DEST, "foreign");
        if (i == 3) { fx_add(HID_LEGACY, other); fx_delete(pageSrc); }
        CHECK(inst_w95_rec_sum(&rec, "hidclass.sys", other) && record_write(),
              "save the earlier package's SUM");
        options.List = 1;
        CHECK(inst_w95_plan_out() == INST_EXIT_DONE &&
              (strstr(output, "the legacy hidclass.sys in") != NULL) == (i != 2),
              "the plan names the legacy removal only where it can happen");
        options.List = 0;
        CHECK((inst_w95_run() == INST_EXIT_FAILED) == (i == 3), "run over the legacy copies");
        CHECK(record_read(0) == 1 && sum_recorded("hidclass.sys") == (i >= 2),
              "the SUM stays while the migration is not complete");
        CHECK(file_state(bak) == (i >= 2) && file_state(tmp) == (i >= 1) &&
              file_state(HID_LEGACY) == (i == 3),
              "only recorded bytes go, and only after the new stand-in is recorded");
    }

    /* StaticVxD in SYSTEM32\DRIVERS: the legacy copy is the stand-in. */
    for (j = 0; j < 6; j++) {
        static const char bak[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\hidclass.RD~";
        i = j % 3;
        hid_ready(hash, "C:\\WIN\\SYSTEM32\\DRIVERS\\WINWDM.386");
        if (j >= 3) {       /* named through the folder's 8.3 name */
            fxAlias[0] = "C:\\WIN~1\\SYSTEM32\\DRIVERS";
            fxAlias[1] = "C:\\WIN\\SYSTEM32\\DRIVERS";
            staticVxd = "C:\\WIN~1\\SYSTEM32\\DRIVERS\\WINWDM.386";
        }
        fx_add(i == 2 ? bak : HID_LEGACY, i == 1 ? hash : other);
        CHECK(inst_w95_rec_sum(&rec, "hidclass.sys", i == 1 ? hash : other) &&
              record_write(), "save the SUM of the copy in use");
        CHECK(inst_w95_run() == INST_EXIT_DONE && hid_bytes(HID_LEGACY, hash) &&
              file_state(bak) == 0 && record_read(0) == 1 &&
              inst_eq(fx_real(rec.HidPath), HID_LEGACY) && !sum_recorded("hidclass.sys"),
              "the SUM row becomes the receipt and the stand-in stays");
        CHECK(inst_w95_uninstall() == INST_EXIT_DONE && file_state(HID_LEGACY) == 0,
              "the uninstall removes the adopted copy");
    }

    /* The minidriver in use, or not the recorded bytes, at the uninstall:
     * with the stand-in in WINWDM's folder, then the legacy copy alone. */
    for (i = 0; i < 4; i++) {
        static const char mini[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuhdu.sys";
        const char *at = i & 2 ? HID_LEGACY : HID_DEST;
        hid_ready(hash, vxd);
        CHECK(inst_w95_rec_sum(&rec, "rdcuhdu.sys", hash), "record the minidriver");
        if (i & 2) {
            CHECK(inst_w95_rec_sum(&rec, "hidclass.sys", other), "record the legacy copy");
        } else {
            strcpy(rec.HidPath, HID_DEST);
            strcpy(rec.HidHash, other);
        }
        fx_add(at, other);
        fx_add(mini, i & 1 ? "changed" : hash);
        CHECK(record_write(), "save the record");
        if (!(i & 1)) inUse = mini;
        CHECK(inst_w95_uninstall() == INST_EXIT_STEPS && file_state(mini) == 1 &&
              hid_bytes(at, other), "the stand-in stays with its minidriver");
        CHECK(strstr(output, "is kept for the next uninstall") != NULL,
              "the record with its receipt stays too");
        inUse = NULL;
        if (i & 1) fx_delete(mini);
        CHECK(inst_w95_uninstall() == INST_EXIT_DONE && file_state(mini) == 0 &&
              file_state(at) == 0, "the next uninstall removes both");
    }

    /* The changed minidriver stays and the record is all that still names:
     * an unreadable stand-in, an unreadable legacy copy, a legacy recovery
     * copy alone, or an open publication whose leftover is in use or cannot be
     * looked up. */
    for (i = 0; i < 6; i++) {
        static const char mini[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuhdu.sys";
        static const char *const left[] = { HID_DEST, HID_LEGACY,
            "C:\\WIN\\SYSTEM32\\DRIVERS\\hidclass.RD~",
            "C:\\WIN\\SYSTEM32\\DRIVERS\\hidclass.RD$",
            "D:\\Other Kit\\hidclass.RD$",
            "D:\\Other Kit\\hidclass.RD$" };
        hid_ready(hash, vxd);
        fx_add(mini, "changed");
        fx_add(left[i], other);
        if (i == 0) {
            strcpy(rec.HidPath, HID_DEST);
            strcpy(rec.HidHash, other);
        } else if (i < 4) {
            CHECK(inst_w95_rec_sum(&rec, "hidclass.sys", other), "record the legacy copy");
        } else {
            strcpy(rec.HidNextPath, HID_DEST);
            strcpy(rec.HidNextHash, hash);
            if (i == 4) inUse = left[i];
        }
        CHECK(record_write(), "save the record");
        if (i < 2 || i == 5) fx_file(left[i])->state = -1;
        CHECK_EQ(inst_w95_uninstall(), INST_EXIT_STEPS, "a covered file is a step left");
        CHECK(file_state(left[i]) != 0 &&
              strstr(output, "is kept for the next uninstall") != NULL,
              "the record stays with the file it covers");
        inUse = NULL;
        if (i < 2 || i == 5) fx_file(left[i])->state = 1;
        fx_delete(mini);
        CHECK(inst_w95_uninstall() == INST_EXIT_DONE && file_state(left[i]) == 0,
              "the next uninstall removes it");
    }

    /* After the new bytes are in place a .RD$ is not Setup's, and a .RD~
     * in a folder the receipt does not name is not either. */
    {
        static const char temp[] = "D:\\Other Kit\\hidclass.RD$";
        static const char bak[] = "D:\\Other Kit\\hidclass.RD~";

        hid_ready(hash, vxd);
        fx_add(HID_FORMER, other);
        fx_add(HID_DEST, hash);
        fx_add(temp, "mine");
        fx_add(bak, other);
        strcpy(rec.HidPath, HID_FORMER);
        strcpy(rec.HidHash, other);
        strcpy(rec.HidNextPath, HID_DEST);
        strcpy(rec.HidNextHash, hash);
        CHECK(record_write(), "save both rows");
        CHECK(inst_w95_uninstall() == INST_EXIT_DONE &&
              file_state(HID_FORMER) == 0 && file_state(HID_DEST) == 0,
              "the stand-ins go by their rows");
        CHECK(file_state(temp) == 1 && file_state(bak) == 1,
              "the files Setup cannot show it wrote stay");
    }

    /* A stopped publication into a new folder, and a minidriver that stays:
     * the former stand-in is not removed yet. */
    {
        static const char mini[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuhdu.sys";

        hid_ready(hash, vxd);
        fx_add(mini, "changed");
        fx_add(HID_FORMER, other);
        fx_add(HID_DEST, hash);
        strcpy(rec.HidPath, HID_FORMER);
        strcpy(rec.HidHash, other);
        strcpy(rec.HidNextPath, HID_DEST);
        strcpy(rec.HidNextHash, hash);
        CHECK(record_write(), "save both rows");
        CHECK(inst_w95_uninstall() == INST_EXIT_STEPS &&
              file_state(HID_FORMER) == 1 && file_state(HID_DEST) == 1,
              "both stand-ins stay while the minidriver does");
        fx_delete(mini);
        CHECK(inst_w95_uninstall() == INST_EXIT_DONE &&
              file_state(HID_FORMER) == 0 && file_state(HID_DEST) == 0,
              "the next uninstall removes both");
    }
}

/* Setup run again with nothing ticked. */
static void hid_owed_work(const char *hash, const char *other)
{
    static const char mini[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuhdu.sys";
    static const char inf[] = "C:\\WIN\\INF\\OTHER\\rdcuhdu.inf";
    enum { WHOLE, NO_CONTROLLER, MISSING, FOREIGN, OLD, OPEN, LEGACY,
           NO_IMAGE, OLD_INF, NO_WINWDM, OWED_CASES };
    int i;

    for (i = 0; i < OWED_CASES; i++) {
        int owed = i >= MISSING && i != FOREIGN && i != NO_WINWDM;

        hid_ready(hash, "D:\\Other Kit\\ALT.386");
        fx_add(HID_DEST, hash);
        fx_add(mini, hash);
        fx_add(inf, hash);
        strcpy(rec.HidPath, HID_DEST);
        strcpy(rec.HidHash, i == OLD ? other : hash);
        if (i == MISSING) fx_delete(HID_DEST);
        if (i == FOREIGN || i == OLD) fx_add(HID_DEST, i == OLD ? other : "foreign");
        if (i == OPEN) {
            strcpy(rec.HidNextPath, HID_DEST);
            strcpy(rec.HidNextHash, hash);
        }
        if (i == LEGACY)
            CHECK(inst_w95_rec_sum(&rec, "hidclass.sys", other), "keep a legacy SUM");
        if (i == NO_IMAGE) fx_delete(mini);
        if (i == OLD_INF) fx_add(inf, other);
        if (i == NO_WINWDM) wwdmKey = WWDM_ABSENT;
        nCtl = i != NO_CONTROLLER;
        memset(&ctls[0], 0, sizeof(ctls[0]));
        ctls[0].Ctrl.Owner = STK_O_OURS;
        CHECK(record_write(), "save the receipt");
        output[0] = 0;
        CHECK_EQ(hid_owed(), owed, "USB HID work left by an earlier run");
        CHECK(output[0] == 0, "looking for work says nothing");
        CHECK_EQ(inst_w95_plan_out(), owed ? -1 : INST_EXIT_DONE, "the plan's no-work check");
        confirmed = 0;
        CHECK_EQ(inst_w95_ask(), owed ? -1 : INST_EXIT_DONE, "the no-work check before the run");
        CHECK_EQ(confirmed, owed, "ask only where there is work");
        if (owed) {
            CHECK_EQ(inst_w95_run(), INST_EXIT_DONE, "do the work");
            nCtl = 1;
            CHECK(!hid_owed(), "the work is done once");
        }
    }
}

static void hid_class_95(void)
{
    static const char *const paths[][2] = {
        { "C:\\WIN\\WINWDM\\WINWDM.386", "C:\\WIN\\WINWDM\\hidclass.sys" },
        { "D:\\Other Kit\\ALT.386", "D:\\Other Kit\\hidclass.sys" },
        { "E:\\WINWDM.386", "E:\\hidclass.sys" },
        { "WINWDM.386", "" },
        { "C:WINWDM.386", "" }
    };
    static const char vxd[] = "D:\\Other Kit\\ALT.386";
    static const char dest[] = "D:\\Other Kit\\hidclass.sys";
    static const char temp[] = "D:\\Other Kit\\hidclass.RD$";
    static const char aside[] = "D:\\Other Kit\\hidclass.RD~";
    static const char former[] = "E:\\Former Kit\\hidclass.sys";
    static const char legacy[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\hidclass.sys";
    static const char mini[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuhdu.sys";
    static const char inf[] = "C:\\WIN\\INF\\OTHER\\rdcuhdu.inf";
    char from[W95_PATH], longVxd[W95_PATH], hash[65], other[65], actual[65];
    unsigned int i;
    enum {
        NEW_COPY, KEEP_PACKAGE, KEEP_RECEIPT, KEEP_FOREIGN, REFRESH, MOVED,
        MOVED_CHANGED, NO_KEY, NO_VALUE, NO_VXD, EXPAND_VALUE,
        STALE_TEMP, PARTIAL_TEMP, LATE_FOREIGN, LATE_PACKAGE, BAD_SUM, CASES
    };

    for (i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
        reset();
        wwdmKey = WWDM_PRESENT;
        staticVxd = paths[i][0];
        fx_add(staticVxd, "WINWDM image");
        CHECK(hid_target(from) == (i < 3), "only absolute StaticVxD paths resolve");
        if (i < 3) CHECK(strcmp(from, paths[i][1]) == 0, "use the VxD's folder");
    }
    reset();
    strcpy(longVxd, "D:\\");
    i = W95_PATH - (unsigned int)strlen("hidclass.sys");
    memset(longVxd + 3, 'x', i - 4);
    strcpy(longVxd + i - 1, "\\A.386");
    staticVxd = longVxd;
    wwdmKey = WWDM_PRESENT;
    fx_add(staticVxd, "WINWDM image");
    CHECK(inst_wwdm_95_image(from, sizeof(from)), "the VxD path itself fits");
    CHECK(!hid_target(from), "reject a folder and HID name reaching MAX_PATH");

    inst_sha256((const unsigned char *)"package", 7, hash);
    inst_sha256((const unsigned char *)"other", 5, other);
    for (i = 0; i < CASES; i++) {
        int usable = i != KEEP_FOREIGN && (i < NO_KEY || i > EXPAND_VALUE) &&
                     i != PARTIAL_TEMP && i != LATE_FOREIGN && i != STALE_TEMP;
        int owned = i == NEW_COPY || i == REFRESH || i == MOVED ||
                    i == MOVED_CHANGED || i == BAD_SUM;

        reset();
        hid_package(hash);
        wwdmKey = i == NO_KEY ? WWDM_ABSENT : WWDM_PRESENT;
        staticVxd = i == NO_VALUE ? NULL : vxd;
        if (i != NO_VXD) fx_add(vxd, "WINWDM image");
        if (i == EXPAND_VALUE) staticVxdType = REG_EXPAND_SZ;
        if (i == KEEP_PACKAGE) fx_add(dest, hash);
        if (i == KEEP_FOREIGN || i == KEEP_RECEIPT || i == REFRESH) fx_add(dest, other);
        if (i == KEEP_RECEIPT || i == REFRESH || i == MOVED || i == MOVED_CHANGED) {
            strcpy(rec.HidPath, i == REFRESH ? dest : former);
            strcpy(rec.HidHash, other);
            if (i != REFRESH) fx_add(former, i == MOVED_CHANGED ? hash : other);
        }
        if (i == NEW_COPY || i == REFRESH) {
            fx_add(legacy, i == NEW_COPY ? hash : other);
            CHECK(inst_w95_rec_sum(&rec, "hidclass.sys", hash), "add legacy SUM");
        }
        if (i == STALE_TEMP) fx_add(temp, other);
        if (i == PARTIAL_TEMP) failCopy = 1;
        if (i == LATE_FOREIGN || i == LATE_PACKAGE)
            lateHidHash = i == LATE_FOREIGN ? other : hash;
        if (i == BAD_SUM) fx_delete(pageSrc);
        if (rec.HidPath[0] || rec.SumCount) CHECK(record_write(), "save prior receipt");
        if (i == KEEP_FOREIGN || i == REFRESH) {
            options.List = 1;
            CHECK(inst_w95_plan_out() == INST_EXIT_DONE, "print the HID install plan");
            if (i == KEEP_FOREIGN) {
                CHECK(strstr(output, "Its bytes do not match") != NULL &&
                      strstr(output, "The class driver rdcuhdu.inf") == NULL,
                      "the plan omits the minidriver for an incompatible stand-in");
            } else {
                CHECK(strstr(output, "hidclass.sys: refresh in") != NULL &&
                      strstr(output, "The class driver rdcuhdu.inf") != NULL,
                      "the plan shows both the refresh and the minidriver");
                CHECK(strstr(output, "the legacy hidclass.sys in") != NULL,
                      "the install plan lists the legacy SUM removal");
            }
            options.List = 0;
            output[0] = '\0';
        }

        {
            int code = inst_w95_run();

            CHECK((code == INST_EXIT_FAILED) == (i == PARTIAL_TEMP || i == STALE_TEMP || i == BAD_SUM),
                  "copy and SUM failures are reported");
        }
        CHECK(file_state(mini) == (usable && i != BAD_SUM) &&
              file_state(inf) == (usable && i != BAD_SUM),
              "stage USB HID only with an accepted stand-in and recorded package");
        CHECK(file_state(temp) == (i == STALE_TEMP),
              "discard Setup's partial copy and keep a file no row names");
        CHECK(file_state(former) == (i == MOVED_CHANGED || i == KEEP_RECEIPT),
              "remove only the matching old copy when changing the receipt");
        CHECK(record_read(0) == 1, "read back the install receipt");
        CHECK(!rec.HidNextPath[0], "no publication is left open");
        if (owned) {
            CHECK(inst_eq(rec.HidPath, dest) && inst_eq(rec.HidHash, hash),
                  "record the full path and new hash");
            CHECK(file_hash(dest, actual, NULL) && inst_eq(actual, hash),
                  "publish current package bytes");
        } else if (i == KEEP_RECEIPT) {
            CHECK(inst_eq(rec.HidPath, former) && inst_eq(rec.HidHash, other),
                  "matching bytes at another path do not move the receipt");
        } else {
            CHECK(!rec.HidPath[0], "do not claim an unreceipted kept copy");
        }
        CHECK(file_state(legacy) == (i == REFRESH) && !sum_recorded("hidclass.sys"),
              "retire the legacy SUM and keep only a changed legacy copy");
        if (i >= NO_KEY && i <= EXPAND_VALUE)
            CHECK(strstr(output, W95_HID_SKIP) != NULL, "explain the StaticVxD skip");
        if (i == KEEP_FOREIGN || i == LATE_FOREIGN)
            CHECK(file_hash(dest, actual, NULL) && inst_eq(actual, other) &&
                  strstr(output, "Its bytes do not match") != NULL,
                  "explain the skip and preserve the incompatible destination");
        if (i == BAD_SUM) {
            CHECK(strstr(output, "Setup stopped.") != NULL &&
                  strstr(output, "nothing is changed") == NULL,
                  "a package SUM error after publication reports that setup stopped");
        }
        if (i != REFRESH) fx_delete(vxd);
        hidFoldersRemoved = 0;
        CHECK(inst_w95_uninstall() == INST_EXIT_DONE, "uninstall uses the saved path");
        CHECK(hidFoldersRemoved == ((owned || i == KEEP_RECEIPT) &&
              i != REFRESH),
              "remove an empty receipted folder and keep a populated one");
        CHECK(file_state(dest) == (!owned &&
              (usable || i == KEEP_FOREIGN || i == LATE_FOREIGN)),
              "remove the owned copy and keep foreign or changed bytes");
    }

    reset();
    hid_package(hash);
    wwdmKey = WWDM_PRESENT;
    staticVxd = vxd;
    fx_add(vxd, "WINWDM image");
    fx_add(legacy, hash);
    CHECK(inst_w95_rec_sum(&rec, "hidclass.sys", hash) && record_write(),
          "save the legacy SUM before the blocked removal");
    inUse = legacy;
    CHECK(inst_w95_run() == INST_EXIT_STEPS &&
          strstr(output, W95_HID_LEGACY_SKIP) != NULL,
          "explain that a blocked legacy removal skips USB HID");
    CHECK(file_state(legacy) == 1 && file_state(mini) == 0 &&
          file_state(inf) == 0 && record_read(0) == 1 &&
          sum_recorded("hidclass.sys"), "retain the legacy file and its SUM");
    CHECK(file_state(dest) == 1 && inst_eq(rec.HidPath, dest),
          "the new stand-in is there with its receipt before the old one goes");

    for (i = 0; i < 3; i++) {
        reset();
        hid_package(hash);
        wwdmKey = WWDM_PRESENT;
        staticVxd = vxd;
        fx_add(vxd, "WINWDM image");
        fx_add(dest, other);
        strcpy(rec.HidPath, dest);
        strcpy(rec.HidHash, other);
        CHECK(record_write(), "save receipt before the interrupted refresh");
        /* The copy, the rename into place, then the rename back too. */
        failCopy = i == 0;
        failHidMove = i != 0;
        hidMoveHeld = i == 2;
        CHECK((inst_w95_run() == INST_EXIT_FAILED) == (i != 1),
              "a failed refresh with usable bytes goes on");
        if (i == 2) {
            CHECK(file_state(dest) == 0 && file_state(aside) == 1 &&
                  file_state(mini) == 0 && record_read(0) == 1 &&
                  inst_eq(rec.HidNextPath, dest) && inst_eq(rec.HidHash, other),
                  "both rows cover the file set aside");
        } else {
            CHECK(file_hash(dest, actual, NULL) && inst_eq(actual, other) &&
                  file_state(temp) == 0 && file_state(aside) == 0 &&
                  record_read(0) == 1 && inst_eq(rec.HidHash, other) &&
                  !rec.HidNextPath[0], "a failed refresh leaves the old copy in place");
        }
        failCopy = failHidMove = hidMoveHeld = 0;
        CHECK(inst_w95_run() == INST_EXIT_DONE, "the next run finishes the refresh");
        CHECK(file_hash(dest, actual, NULL) && inst_eq(actual, hash) &&
              file_state(temp) == 0 && file_state(aside) == 0 &&
              file_state(inf) == 1 && file_state(mini) == 1 &&
              record_read(0) == 1 && inst_eq(rec.HidHash, hash) &&
              !rec.HidNextPath[0], "the next run publishes and records the new bytes");
    }
    hid_stopped_runs(hash, other);
    hid_owed_work(hash, other);

    for (i = 0; i < 3; i++) {
        reset();
        options.Yes = 1;
        fx_add(legacy, i == 1 ? other : hash);
        if (i != 2) {
            CHECK(inst_w95_rec_sum(&rec, "hidclass.sys", hash) && record_write(),
                  "save the legacy SUM before uninstall");
        }
        options.List = 1;
        CHECK(uninstall_plan(0) == INST_EXIT_DONE, "print the HID uninstall plan");
        CHECK((strstr(output, "the legacy hidclass.sys in") != NULL) == (i != 2),
              "the uninstall plan lists legacy removal only with a SUM row");
        options.List = 0;
        CHECK(inst_w95_uninstall() == INST_EXIT_DONE, "uninstall the legacy package");
        CHECK(file_state(legacy) == (i != 0),
              "uninstall removes only a legacy copy whose SUM matches");
    }

    for (i = 0; i < 2; i++) {
        reset();
        options.Yes = 1;
        strcpy(rec.HidPath, i ? "C:\\WIN\\SYSTEM\\hidclass.sys" : "C:\\WIN\\hidclass.sys");
        strcpy(rec.HidHash, hash);
        fx_add(rec.HidPath, hash);
        CHECK(record_write(), "save receipt in a protected folder");
        CHECK(inst_w95_uninstall() == INST_EXIT_DONE && hidFoldersRemoved == 0,
              "keep the Windows and SYSTEM directories");
    }
}

/* The window's Components page (inst_w95_choose): the plan, the answers after
 * it and the boxes read back are the choices, whatever was chosen before, and
 * the first choices give the first plan's text again. */
static void page_controller(int i, int type, int state, int owner)
{
    memset(&ctls[i], 0, sizeof(ctls[i]));
    sprintf(ctls[i].Id, "PCI\\CTL%d", i);
    ctls[i].Ctrl.Type = type;
    ctls[i].Ctrl.State = state;
    ctls[i].Ctrl.Owner = owner;
    ctls[i].Model = 1;
}

/* The questions after Summary, answered as rdcuwiz.c's w95_wiz_ask does. */
static int pageTb, pageAudio, pageNet;
static int page_answer(int kind, const char *text, char *b, size_t n)
{
    int yes = kind == INST_Q_TB ? pageTb : kind == INST_Q_NTAUDIO ? pageAudio : pageNet;

    (void)text;
    CHECK(kind == INST_Q_TB || kind == INST_Q_NTAUDIO || kind == INST_Q_TBNET,
          "the window knows the question");
    inst_copy(b, yes ? "Y" : "N", n);
    return 1;
}

static void page_start(const INST_W95_OPS *base, INST_W95_OPS *front)
{
    int i;

    reset();
    base_package();
    for (i = 0; i < W95_AUDIO_FILES; i++) audio_source(i);
    *front = *base;
    front->Window = 1;
    front->Ask = page_answer;
    ops = front;
    givenOpts = NULL;
    cmPick = -1;
    CHECK(audio_read(), "the page's audio set is whole");
    cmThere = 1;
    pfwPresent = 1;
}

static int page_ask(void)
{
    inst_w95_plan_choices(&pageTb, &pageAudio, &pageNet);
    return inst_w95_ask();
}

static void window_choices(void)
{
    const INST_W95_OPS *base = ops;
    static INST_W95_OPS front;
    static char text[sizeof(output)];
    int offered[W95_CHOICES], on[W95_CHOICES], first95[W95_CHOICES];
    int mask, i;

    memset(on, 0, sizeof(on));
    page_start(base, &front);
    page_controller(0, STK_T_UHCI, STK_S_UNSERVED, STK_O_NONE);
    page_controller(1, STK_T_EHCI, STK_S_UNSERVED, STK_O_NONE);
    page_controller(2, STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE);
    nCtl = 3;
    output[0] = '\0';
    CHECK_EQ(inst_w95_plan_out(), -1, "the first plan goes on");
    strcpy(text, output);
    inst_w95_boxes(offered, first95);
    CHECK(offered[W95_C_OLD] && offered[W95_C_XHCI] && offered[W95_C_TB] && offered[W95_C_AUDIO],
          "each box the console prints or asks for is offered");
    CHECK(first95[W95_C_OLD] && first95[W95_C_XHCI] && !first95[W95_C_TB] && !first95[W95_C_AUDIO],
          "controllers without a driver ticked, Thunderbolt and audio not");
    /* Up and then down, so that each choice follows a different one. */
    for (i = 0; i < 32; i++) {
        int code, want;

        mask = i < 16 ? i : 31 - i;
        on[W95_C_OLD] = mask & 1; on[W95_C_XHCI] = (mask >> 1) & 1;
        on[W95_C_TB] = (mask >> 2) & 1; on[W95_C_AUDIO] = (mask >> 3) & 1;
        output[0] = '\0';
        want = mask ? -1 : INST_EXIT_DONE;
        CHECK_EQ(inst_w95_choose(on), want, "a plan is made for every choice, none for nothing ticked");
        CHECK((strstr(output, "nothing is changed.") != NULL) == !mask, "Summary says so when nothing is ticked");
        CHECK(ctls[0].Install == on[W95_C_OLD] && ctls[1].Install == on[W95_C_OLD] &&
              ctls[2].Install == on[W95_C_XHCI], "the controllers planned are those ticked");
        CHECK(cmInclude == on[W95_C_TB] && audioSelected == on[W95_C_AUDIO],
              "Thunderbolt and audio are planned as ticked");
        CHECK((strstr(output, "[x] Thunderbolt / USB4") != NULL) == on[W95_C_TB] &&
              (strstr(output, "[x] Class: USB audio and MIDI") != NULL) == on[W95_C_AUDIO],
              "Summary prints the choices");
        CHECK(strstr(output, "[x] Thunderbolt networking") == NULL,
              "networking stays off, it has no box");
        inst_w95_boxes(offered, first95);
        CHECK(memcmp(first95, on, sizeof(on)) == 0, "the page shows its own choices again");
        code = page_ask();
        CHECK_EQ(code, want, "Install goes on with something ticked, else nothing is done");
        CHECK(ctls[0].Install == on[W95_C_OLD] && ctls[2].Install == on[W95_C_XHCI] &&
              cmInclude == on[W95_C_TB] && audioSelected == on[W95_C_AUDIO],
              "the answers after Summary leave the plan as it was");
    }
    on[W95_C_OLD] = on[W95_C_XHCI] = 1; on[W95_C_TB] = on[W95_C_AUDIO] = 0;
    output[0] = '\0';
    CHECK_EQ(inst_w95_choose(on), -1, "back to the first choices");
    CHECK(strcmp(output, text) == 0 && memcmp(&pageOpts, &options, sizeof(options)) == 0,
          "the first choices give the first plan and the switches as given");

    /* An installed driver: ticked, and an untick gives it back as /noxhci does. */
    page_start(base, &front);
    page_controller(0, STK_T_UHCI, STK_S_SERVED, STK_O_OURS);
    page_controller(1, STK_T_XHCI, STK_S_SERVED, STK_O_OURS);
    nCtl = 2;
    CHECK_EQ(inst_w95_plan_out(), -1, "an update's first plan goes on");
    inst_w95_boxes(offered, on);
    CHECK(on[W95_C_OLD] && on[W95_C_XHCI], "an update shows the installed drivers ticked");
    on[W95_C_XHCI] = 0;
    CHECK_EQ(inst_w95_choose(on), -1, "an untick of an installed driver is planned");
    CHECK(gbAct[1] == W95_GB_REMOVE && gbAct[0] == W95_GB_NONE && !ctls[1].Install,
          "only the unticked controller is given back");
    on[W95_C_OLD] = 0;
    CHECK_EQ(inst_w95_choose(on), INST_EXIT_REFUSED, "all given back is the uninstall: refused as on the console");
    on[W95_C_XHCI] = on[W95_C_OLD] = 1;
    CHECK(inst_w95_choose(on) == -1 && !gbAny && ctls[1].Install,
          "a refused choice can be changed back");

    /* Another maker's driver: not ticked first, a tick is /xhci. */
    page_start(base, &front);
    page_controller(0, STK_T_XHCI, STK_S_SERVED, STK_O_OTHER);
    nCtl = 1;
    (void)inst_w95_plan_out();
    inst_w95_boxes(offered, on);
    CHECK(!offered[W95_C_OLD] && offered[W95_C_XHCI] && !on[W95_C_XHCI],
          "another driver's controller is left out until ticked");
    on[W95_C_XHCI] = 1;
    CHECK(inst_w95_choose(on) == -1 && ctls[0].Install && pageOpts.StkTick[STK_T_XHCI],
          "a tick is the console's switch");

    /* Ours and another's under the one box: unticked, ours updated and the
     * other left alone; a tick and an untick again change nothing. */
    page_start(base, &front);
    page_controller(0, STK_T_UHCI, STK_S_SERVED, STK_O_OURS);
    page_controller(1, STK_T_EHCI, STK_S_SERVED, STK_O_OTHER);
    nCtl = 2;
    for (i = 0; i < 3; i++) {
        CHECK_EQ(i == 0 ? inst_w95_plan_out() : inst_w95_choose(on), -1, "a mixed set is planned");
        inst_w95_boxes(offered, on);
        CHECK(on[W95_C_OLD] == (i == 1), "the box starts unticked over another's driver");
        CHECK(ctls[0].Install && ctls[1].Install == (i == 1), "ours is updated, the other left until a tick");
        CHECK(gbAct[0] == W95_GB_NONE && gbAct[1] == W95_GB_NONE, "nothing is given back");
        on[W95_C_OLD] = i == 0;
    }

    /* An xHCI controller of ours beside one that could not be read: updated
     * under the unticked box, so its INF is staged and recorded too. */
    page_start(base, &front);
    page_controller(0, STK_T_XHCI, STK_S_SERVED, STK_O_OURS);
    page_controller(1, STK_T_XHCI, STK_S_UNREAD, STK_O_NONE);
    page_controller(2, STK_T_UHCI, STK_S_UNSERVED, STK_O_NONE);
    nCtl = 3;
    CHECK_EQ(inst_w95_plan_out(), -1, "an unread xHCI beside ours is planned");
    CHECK(!first[STK_T_XHCI] && ctls[0].Install && !ctls[1].Install && !w95_skip_xhci_inf(),
          "ours is updated and its INF is not skipped");

    /* The command line's switches are the first choices; the page wins over them. */
    page_start(base, &front);
    options.Thunderbolt = options.Audio = 1;
    CHECK(audio_read(), "read the set again for /audio");
    page_controller(0, STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE);
    nCtl = 1;
    CHECK_EQ(inst_w95_plan_out(), -1, "a plan with /thunderbolt and /audio");
    inst_w95_boxes(offered, on);
    CHECK(on[W95_C_TB] && on[W95_C_AUDIO], "the switches tick the boxes");
    on[W95_C_TB] = on[W95_C_AUDIO] = 0;
    CHECK(inst_w95_choose(on) == -1 && page_ask() == -1 && !cmInclude && !audioSelected,
          "an untick wins over the switch");
    CHECK(options.Thunderbolt && options.Audio, "the given switches are not written over");

    /* Nothing planned at first, with /noaudio: the page is still reached. */
    page_start(base, &front);
    options.NoAudio = 1;
    page_controller(0, STK_T_XHCI, STK_S_SERVED, STK_O_OTHER);
    nCtl = 1;
    CHECK_EQ(inst_w95_plan_out(), -1, "a first plan with no work goes on to the page");
    inst_w95_boxes(offered, on);
    CHECK(!on[W95_C_XHCI] && !on[W95_C_TB] && !on[W95_C_AUDIO], "nothing is ticked there");
    on[W95_C_AUDIO] = 1;
    CHECK(inst_w95_choose(on) == -1 && page_ask() == -1 && audioSelected, "a tick wins over /noaudio");
    front.Window = 0;
    options.List = 0;
    ops = &front;
    givenOpts = NULL;
    CHECK(audio_read(), "read the set again for the console");
    cmThere = 0;
    CHECK_EQ(inst_w95_plan_out(), INST_EXIT_DONE, "the console's plan ends as before");

    /* /rdcupfw is refused in the plan, not after Install. */
    page_start(base, &front);
    options.Thunderbolt = options.Pfw = 1;
    page_controller(0, STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE);
    nCtl = 1;
    CHECK_EQ(inst_w95_plan_out(), -1, "a plan with /thunderbolt and /rdcupfw");
    inst_w95_boxes(offered, on);
    on[W95_C_TB] = 0;
    CHECK_EQ(inst_w95_choose(on), INST_EXIT_REFUSED, "without Thunderbolt the plan refuses /rdcupfw");
    on[W95_C_TB] = 1;
    CHECK_EQ(inst_w95_choose(on), -1, "and goes on with it again");

    /* The uninstall window and the console have no page. */
    pageOpts.Uninstall = 1;
    CHECK_EQ(inst_w95_choose(on), INST_EXIT_REFUSED, "no choice in the uninstall");
    ops = base;
    CHECK_EQ(inst_w95_choose(on), INST_EXIT_REFUSED, "no choice in the console");
    givenOpts = NULL;
    cmPick = -1;
    reset();
}

/* The class driver sets' boxes (design record 0057, section 19). */
static const char *const setInstalled[INST_SETS][5] = {
    { "C:\\WIN\\INF\\OTHER\\rdcumscw.inf", "C:\\WIN\\INF\\OTHER\\rdcumsiw.inf",
      "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.sys",
      "C:\\WIN\\SYSTEM\\IOSUBSYS\\rdcumsio.pdr", NULL },
    { "C:\\WIN\\INF\\OTHER\\rdcuserw.inf", "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuser.sys",
      "C:\\WIN\\SYSTEM\\rdcusrpd.vxd", NULL, NULL },
    { "C:\\WIN\\INF\\OTHER\\rdcuprnw.inf", "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuprn.sys",
      "C:\\WIN\\SYSTEM\\rdcuprmn.dll", NULL, NULL }
};

static int set_files(int set)
{
    int n = 0, i;

    for (i = 0; i < 5 && setInstalled[set][i] != NULL; i++)
        n += file_state(setInstalled[set][i]) == 1;
    return n;
}

static void sets_package(const char *bytes)
{
    static const char *const names[] = { "rdcumscw.inf", "rdcumsiw.inf", "rdcumsc.sys", "rdcumsio.pdr",
        "rdcuserw.inf", "rdcuser.sys", "rdcusrpd.vxd", "rdcuprnw.inf", "rdcuprn.sys", "rdcuprmn.dll" };
    char path[W95_PATH], hash[65], text[64];
    unsigned int i;

    base_package();
    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        sprintf(text, "%s %s", names[i], bytes);
        inst_sha256((const unsigned char *)text, strlen(text), hash);
        src95(path, sizeof(path), names[i]);
        fx_add(path, hash);
    }
}

/* One console run over what is installed. */
static int sets_run(const char *sw)
{
    char arg[3][32];
    char *argv[4];
    char err[256];
    INST_ENV env;
    int argc = 1;

    memset(&options, 0, sizeof(options));
    memset(&env, 0, sizeof(env));
    argv[0] = "RDCUINST.EXE";
    strcpy(arg[0], "/yes"); argv[argc++] = arg[0];
    if (sw != NULL) { inst_copy(arg[1], sw, sizeof(arg[1])); argv[argc++] = arg[1]; }
    CHECK(inst_parse_args(argc, argv, &options, err, sizeof(err)) == 0 &&
          inst_w95_switches(&options) == NULL, "the switch is taken on Windows 95");
    page_controller(0, STK_T_XHCI, STK_S_SERVED, STK_O_OURS);
    nCtl = 1;
    planned = 0;
    setDevices = serialScanCalls = clears = clearSets = 0;
    output[0] = '\0';
    CHECK(package_read(0), "the package is whole");
    CHECK_EQ(inst_w95_plan_out(), -1, "a plan is made");
    return inst_w95_run();
}

static int set_row(int set)
{
    static char text[W95_REC_BYTES];
    static W95_REC saved;

    strcpy(text, record);
    CHECK(inst_w95_rec_parse(text, &saved), "the saved record is whole");
    return inst_w95_rec_has_set(&saved, inst_set_off_name(set));
}

static void class_sets(void)
{
    static const char *const no[] = { "/nostorage", "/nodrv:rdcuser", "/nodrv:rdcuprn" };
    static const char *const yes[] = { "/storage", "/drv:rdcuser", "/drv:rdcuprn" };
    static const char *const all[] = { "/drv:rdcumsc", "/drv:rdcuser", "/drv:rdcuprn" };
    static const int count[] = { 4, 3, 3 };
    INST_OPTS o;
    int set, i, later;

    memset(&o, 0, sizeof(o));
    for (i = 0; i < INST_SETS; i++) CHECK_EQ(inst_set_switch(&o, i), -1, "no switch says nothing");
    o.ChoiceCount = 1; o.Choice[0].Tick = 1; strcpy(o.Choice[0].Id, "-rdcuser");
    CHECK(inst_set_switch(&o, INST_SET_SER) == 0 && inst_set_switch(&o, INST_SET_PRN) == -1, "/drv:-ID clears the box");
    for (set = 0; set < INST_SETS; set++) {
        /* A first install without it, then an update, then ticked, then
         * unticked, then a removal that stops, then the next run. */
        reset(); prnFake = 1; setDevicesResult = 1;
        sets_package("a");
        CHECK(sets_run(no[set]) != INST_EXIT_REFUSED, "first install with a set left out");
        for (i = 0; i < INST_SETS; i++)
            CHECK_EQ(set_files(i), i == set ? 0 : count[i], "only the set left out is missing");
        CHECK(set_row(set) && !set_row((set + 1) % 3), "the record says what was left out");
        CHECK(clears == 2 && clearSets == (7 & ~(1 << set)), "Windows looks again for the devices of the drivers new here");
        CHECK(setDevices == 0 && serialScanCalls == 0, "nothing to take away");
        CHECK_EQ(prnRegisters, set == INST_SET_PRN ? 0 : 1, "the port monitor is registered with its set");
        sets_package("b");
        CHECK(sets_run(NULL) != INST_EXIT_REFUSED, "an update");
        CHECK(set_files(set) == 0 && set_row(set), "an update does not bring it back");
        CHECK(clears == 2 && clearSets == (7 & ~(1 << set)), "nor its devices");
        clearResult = set == 0 ? 1 : set == 1 ? -1 : 0;
        options.Defaults = 1;
        CHECK(set_defaults_clear() && inst_w95_rec_has_set(&rec, inst_set_off_name(set)),
              "/defaults keeps the choice");
        CHECK(sets_run(set & 1 ? all[set] : yes[set]) != INST_EXIT_REFUSED, "ticked later");
        CHECK(set_files(set) == count[set] && !set_row(set), "it is installed and the row is gone");
        CHECK(clears == 3 && clearSets == 7, "its devices are looked for as well");
        CHECK((strstr(output, "of 1 USB device again") != NULL) == (set == 0) &&
              (strstr(output, "may stay without") != NULL) == (set == 1), "what came of it is said");
        clearResult = 0;
        for (later = 0; later < 2; later++) {
            setDevicesResult = later; serialScanFails = !later;
            i = sets_run(later ? NULL : no[set]);
            CHECK_EQ(i, later ? INST_EXIT_RESTART : INST_EXIT_STEPS, "taken away, or steps left");
            CHECK(set_row(set) && set_files(set) == (later ? 0 : count[set]),
                  "the files stay while a device does, and the next run takes them");
            CHECK_EQ(setDevices + serialScanCalls, 1, "the devices go first");
        }
        serialScanFails = 0;
        CHECK(!set_recorded(set) && !rec.Printer == (set == INST_SET_PRN), "no sum of it is left");
        CHECK_EQ(sets_run(NULL), INST_EXIT_DONE, "after that there is nothing to take away");
        CHECK(setDevices == 0 && serialScanCalls == 0, "and no device is looked for");
        for (i = 0; i < INST_SETS; i++) if (i != set) CHECK_EQ(set_files(i), count[i], "the others stay");
    }
    /* A file that is not what the record names stays. */
    reset(); prnFake = 1; setDevicesResult = 1;
    sets_package("a");
    sets_run(NULL);
    fx_add(setInstalled[INST_SET_STOR][2], "3333333333333333333333333333333333333333333333333333333333333333");
    sets_run("/nostorage");
    CHECK_EQ(set_files(INST_SET_STOR), 1, "a changed file is left, the recorded ones go");
    /* The unit INF's earlier name goes too. */
    reset(); prnFake = 1;
    sets_package("a");
    sets_run(NULL);
    fx_add("C:\\WIN\\INF\\OTHER\\rdcumsio.inf", "4444444444444444444444444444444444444444444444444444444444444444");
    inst_w95_rec_sum(&rec, "rdcumsio.inf", "4444444444444444444444444444444444444444444444444444444444444444");
    CHECK(record_write(), "record an earlier storage unit INF");
    sets_run("/nostorage");
    CHECK(!file_state("C:\\WIN\\INF\\OTHER\\rdcumsio.inf"), "and is removed with the set");
    /* A port monitor of another maker: the printer driver stays. */
    reset(); prnFake = 1;
    sets_package("a");
    sets_run(NULL);
    prnSub = 1;
    CHECK_EQ(sets_run("/nodrv:rdcuprn"), INST_EXIT_STEPS, "a monitor with ports of its own is kept");
    CHECK(set_files(INST_SET_PRN) == 3 && set_row(INST_SET_PRN) && setDevices == 0, "with its driver and its device");
    /* The registration names another DLL: ours stays beside it, recorded
     * for the uninstall, and is no work for the next run. */
    reset(); prnFake = 1;
    sets_package("a");
    sets_run(NULL);
    prnDriver = "foreign.dll";
    CHECK_EQ(sets_run("/nodrv:rdcuprn"), INST_EXIT_RESTART, "the printer driver goes");
    CHECK(set_files(INST_SET_PRN) == 1 && file_state(setInstalled[INST_SET_PRN][2]) == 1 && sum_recorded("rdcuprmn.dll"),
          "the port monitor's file stays, with its sum");
    CHECK(prnDeletes == 0 && strstr(output, "left") != NULL, "and Setup says so");
    CHECK_EQ(sets_run(NULL), INST_EXIT_DONE, "the next run");
    CHECK_EQ(setDevices, 0, "has nothing to take away");
    fx_add("C:\\WIN\\SYSTEM\\rdcuprmn.RD~", fx_file(setInstalled[INST_SET_PRN][2])->sha);
    CHECK(set_recorded(INST_SET_PRN), "a copy left beside it is work");
    setDevices = 0;
    CHECK_EQ(sets_run(NULL), INST_EXIT_RESTART, "for the next run");
    CHECK_EQ(setDevices, 0, "which removes no device, one there now is another's");
    CHECK(file_state("C:\\WIN\\SYSTEM\\rdcuprmn.RD~") == 0 && !set_recorded(INST_SET_PRN), "which ends it");
    fx_add("C:\\WIN\\SYSTEM\\rdcuprmn.RD~", "6666666666666666666666666666666666666666666666666666666666666666");
    CHECK(!set_recorded(INST_SET_PRN), "another's file of that name is none");
    fx_file("C:\\WIN\\SYSTEM\\rdcuprmn.RD~")->state = -1;
    CHECK(set_recorded(INST_SET_PRN), "one that cannot be read is work until it can");
    fx_file("C:\\WIN\\SYSTEM\\rdcuprmn.RD~")->state = 1;
    fx_delete("C:\\WIN\\SYSTEM\\rdcuprmn.RD~");
    prnDriver = "rdcuprmn.dll";
    CHECK(set_recorded(INST_SET_PRN), "until the registration is ours again");
    /* Stopped before the port monitor was put in place. */
    reset(); prnFake = 1;
    sets_package("a");
    sets_run(NULL);
    fx_add("C:\\WIN\\SYSTEM\\rdcuprmn.RD$", fx_file(setInstalled[INST_SET_PRN][2])->sha);
    fx_delete(setInstalled[INST_SET_PRN][2]);
    prnOpen = ERROR_FILE_NOT_FOUND;
    CHECK_EQ(sets_run("/nodrv:rdcuprn"), INST_EXIT_RESTART, "the printer driver goes after a stopped install");
    CHECK_EQ(file_state("C:\\WIN\\SYSTEM\\rdcuprmn.RD$"), 0, "with the copy that was never put in place");
    CHECK_EQ(sets_run(NULL), INST_EXIT_DONE, "and the next run has no work");
    /* Another DLL in its place, and the copy a stopped run set aside. */
    reset(); prnFake = 1;
    sets_package("a");
    sets_run(NULL);
    fx_add("C:\\WIN\\SYSTEM\\rdcuprmn.RD~", fx_file(setInstalled[INST_SET_PRN][2])->sha);
    fx_add(setInstalled[INST_SET_PRN][2], "5555555555555555555555555555555555555555555555555555555555555555");
    CHECK_EQ(sets_run("/nodrv:rdcuprn"), INST_EXIT_RESTART, "the printer driver goes, another's DLL stays");
    CHECK(file_state(setInstalled[INST_SET_PRN][2]) == 1 && file_state("C:\\WIN\\SYSTEM\\rdcuprmn.RD~") == 0, "without our copy");
    CHECK_EQ(sets_run(NULL), INST_EXIT_DONE, "and nothing is left to do");
    /* A driver that stays could not be put in place: nothing is taken away. */
    reset(); prnFake = 1; setDevicesResult = 1;
    sets_package("a");
    sets_run(NULL);
    sets_package("b");
    failName = "rdcuser.sys";
    CHECK_EQ(sets_run("/nostorage"), INST_EXIT_FAILED, "an update that fails");
    CHECK(set_files(INST_SET_STOR) == 4 && setDevices == 0 && strstr(output, "kept for now") != NULL,
          "keeps the drivers to take away");
    CHECK_EQ(clears, 0, "and clears no entry");
    failName = NULL;
    CHECK_EQ(sets_run(NULL), INST_EXIT_RESTART, "the next run");
    CHECK(set_files(INST_SET_STOR) == 0 && set_files(INST_SET_SER) == 3, "ends both");
    reset();
}

/* The page's boxes for them. */
static void class_set_boxes(void)
{
    const INST_W95_OPS *base = ops;
    static INST_W95_OPS front;
    int offered[W95_CHOICES], on[W95_CHOICES];
    int set;

    page_start(base, &front);
    sets_package("a");
    CHECK(package_read(0), "the package is whole");
    page_controller(0, STK_T_XHCI, STK_S_UNSERVED, STK_O_NONE);
    nCtl = 1;
    CHECK_EQ(inst_w95_plan_out(), -1, "the first plan");
    inst_w95_boxes(offered, on);
    for (set = 0; set < INST_SETS; set++)
        CHECK(offered[W95_C_SETS + set] && on[W95_C_SETS + set], "each set has a box, ticked");
    for (set = 0; set < INST_SETS; set++) {
        char line[96];

        on[W95_C_SETS + set] = 0;
        output[0] = '\0';
        CHECK_EQ(inst_w95_choose(on), -1, "a set left out still installs the rest");
        CHECK(strcmp(inst_set_box(set), set == INST_SET_STOR ?
                     "USB Mass Storage drivers (including UAS)" :
                     inst_set_label(set)) == 0,
              "the storage box names UAS, the plan's line does not");
        sprintf(line, "[ ] %s", inst_set_label(set));
        CHECK(strstr(output, line) != NULL, "Summary shows the box without a tick");
        inst_w95_boxes(offered, on);
        CHECK(!on[W95_C_SETS + set] && offered[W95_C_SETS + set], "the page shows it again");
        on[W95_C_SETS + set] = 1;
    }
    CHECK_EQ(inst_w95_choose(on), -1, "all ticked again");
    CHECK(setPick[0] < 0 && setPick[1] < 0 && setPick[2] < 0, "the first choices are no switch");
    on[W95_C_XHCI] = 0;
    CHECK_EQ(inst_w95_choose(on), INST_EXIT_DONE, "the sets alone are no work");
    ops = base;
    givenOpts = NULL;
    reset();
}

int main(void)
{
    static INST_W95_OPS front;
    RdcuHostNoDialogs();
    front.Refuse = fx_out;
    front.Ask = ask; front.Confirm = confirm; front.Guard = ready;
    front.PfwRead = pfw_read; front.HelperReady = ready; front.HelperJob = job;
    front.HelperStopped = stopped; front.Changed = change; front.Opts = &options; ops = &front;
    front.PfwRun = pfw_run;
    front.RemoveDevices = devices_removed;
    front.ClearRefused = clear_refused;
    front.SelfName = "RDCUINST.EXE";
    hid_class_95();
    serial_uninstall_scan();
    usb_vxd_mode();
    usb_vxd_run();
    native_net_install();
    native_net_vxd_run();
    native_net_multiple_cm();
    native_net_receipt();
    controller_registry_read();
    native_net_uninstall();
    native_net_removes_protocols(0);
    native_net_removes_protocols(1);
    native_net_shared_class_key(0, 0);
    native_net_shared_class_key(1, 0);
    native_net_shared_class_key(0, 1);
    native_net_shared_class_key(1, 1);
    native_net_opt_out_without_cm();
    retired_net_upgrade();
    retired_net_registry();
    retired_net_plan_and_steps();
    hosted_receipt_uninstall();
    audio_nt_only();
    audio_cases();
    audio_retry();
    audio_route();
#ifdef INST_PM_KEY
    printer_monitor_95_plan();
#endif
    printer_monitor_95_entry();
    serial_port_95_ownership();
    serial_port_95_update();
    serial_port_95_failure();
    serial_port_95_leftovers();
    serial_owed_95();
    first_release_text();
    window_choices();
    class_sets();
    class_set_boxes();
    printf("test_ext_w95w: %d checks, %d failures\n", checks, failures); return failures != 0;
}

