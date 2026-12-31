/* rdcu_inst_w95w.c - the install on Windows 95, read from and done on the
 * system (design record 0057, section 7 and step 5; questions 1192, 1194
 * and 1327 to 1331). The rules are rdcu_inst_w95.c's; this file reads what
 * they need, prints the plan, and acts. This project's own file, outside
 * the arrival plan.
 *
 * The order (record 0057, section 7): before any change, the guard, the
 * supplement's check (question 1194), the controllers and usbd.sys read;
 * then the package's INFs put in the Windows folder's INF\OTHER, usbd.sys
 * placed (design record 0024, sections 8 and 9), and RDCUDI.EXE's install
 * job on each ticked controller from the INF in the package's 95\
 * folder (or USBDRV\<class>\95\), so that SETUPX copies the image from
 * beside it (question 1192);
 * the record written first and after each change, each controller in it
 * before its job. The uninstall: the helper's remove job on each
 * controller the record names that this project's driver still runs, the
 * INFs and images the record's hashes name taken away, usbd.sys by design
 * record 0024's rule, the record last. */

#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rdcu_inst_regstr.h"

#include "rdcu_inst_eng.h"
#include "rdcu_inst_jrnw.h"
#include "rdcu_inst_una.h"
#include "rdcu_inst_w95w.h"
#include "rdcu_inst_wwdm.h"
#include "rdcu_inst_wwdmw.h"
#include "rdcu_inst_safew.h"

#define W95_PATH    MAX_PATH
#define W95_PAGE    "rdcupg.dll"

static const INST_W95_OPS *ops;

static int pfwPresent;
static int pfwMailbox;
static int pfwMode;
static char root[W95_PATH];         /* the package root                     */
static char winDir[W95_PATH];       /* the Windows folder                   */
static char infSrc[W95_INFS][W95_PATH];    /* the three hosted controller INFs     */
static char infShort[W95_INFS][W95_PATH];  /* their 8.3 forms, for the helper      */
static const char *const infName[W95_INFS] = { W95_INF_XHCI, W95_INF_EHCI, W95_INF_CM };
static const char *const imgName[W95_INFS] = { "rdcuxhci.sys", "rdcuehci.sys", "rdcucm.sys" };
/* The class drivers of design record 0071, beside the controllers': the
 * HID minidriver rdcuhdu.sys with its class stand-in hidclass.sys, the
 * serial front end rdcuser.sys, and the storage front end's set rdcumscw.inf,
 * rdcumsiw.inf, rdcumsc.sys and rdcumsio.pdr. Each class INF goes in
 * INF\OTHER, each image in SYSTEM32\DRIVERS, and the storage port driver
 * file in SYSTEM\IOSUBSYS, where the I/O Supervisor loads it for a unit's
 * child devnode; a file the class build did not make is not a fault, and
 * nothing of it is put in place. */
static char clsInfSrc[3][W95_PATH];
static char clsImgSrc[3][W95_PATH];
static char clsExtraSrc[W95_PATH];
static const char *const clsInfName[3] = { "rdcuhdu.inf", "rdcuserw.inf", "rdcuprnw.inf" };
static const char *const clsImgName[3] = { "rdcuhdu.sys", "rdcuser.sys", "rdcuprn.sys" };
static const char *const clsExtraName = "hidclass.sys";
static int clsInfThere[3];      /* the INF and its image both carried      */
static char prnMonSrc[W95_PATH];
static const char serialPortName[] = "rdcusrpd.vxd";
static char serialPortSrc[W95_PATH];
static int clsHid;              /* hidclass.sys carried                    */
/* The storage set of design record 0071, carried whole or not at all. */
static char mscInfSrc[2][W95_PATH];
static char mscImgSrc[W95_PATH];
static char mscPdrSrc[W95_PATH];
static const char *const mscInfName[2] = { "rdcumscw.inf", "rdcumsiw.inf" };
static const char *const mscImgName = "rdcumsc.sys";
static const char *const mscPdrName = "rdcumsio.pdr";
static int mscThere;            /* the storage set carried                */
/* The class driver sets with a box (design record 0057, section 19): the
 * plan's choice, and the page's, -1 not changed. */
static int setOn[INST_SETS] = { 1, 1, 1 };
static int setPick[INST_SETS] = { -1, -1, -1 };
/* The files of a set as the record names them, the storage unit INF's
 * earlier name with them. */
static const char *const setFiles[INST_SETS][5] = {
    { "rdcumscw.inf", "rdcumsiw.inf", "rdcumsio.inf", "rdcumsc.sys",
      "rdcumsio.pdr" },
    { "rdcuserw.inf", "rdcuser.sys", "rdcusrpd.vxd", NULL, NULL },
    { "rdcuprnw.inf", "rdcuprn.sys", "rdcuprmn.dll", NULL, NULL }
};

static int set_there(int set)
{
    return set == INST_SET_STOR ? mscThere : clsInfThere[set];
}

/* A set left out is one that the package does not carry. */
static int set_in(int set)
{
    return set_there(set) && setOn[set];
}

/* clsInfName[0] is the HID minidriver, which has no box; [1] and [2] are
 * INST_SET_SER and INST_SET_PRN. */
static int cls_in(int i)
{
    return i == 0 ? clsInfThere[0] : set_in(i);
}

#define W95_AUDIO_IMAGES 2
#define W95_AUDIO_FILES  4
static const char *const audioName[W95_AUDIO_FILES] = {
    "rdcuaud.sys", "rdcumidi.sys", "rdcuau95.inf", "rdcumd95.inf"
};
static char audioSrc[W95_AUDIO_FILES][W95_PATH];
static char audioHash[W95_AUDIO_FILES][65];
static int audioAvailable;
static int audioSelected;
static char usbdSrc[W95_PATH];
static char pageSrc[W95_PATH];
static INST_U32 usbdPkgVer[4];
static char usbdPath[2][W95_PATH];  /* SYSTEM32\DRIVERS, SYSTEM             */
static W95_USBD_SEEN usbdSeen[2];
static int usbdHow = -1;
static int usbdWhere;

static W95_CTL ctls[W95_MAX_CTLS];
static int nCtl;
static STK_BOX box[STK_TYPES];
static int first[STK_TYPES];
static int planned;
static STK_BOX cmBox;
static int cmInclude;
/* The window's boxes over the command line's switches (inst_w95_choose). */
static INST_W95_OPS pageOps;
static INST_OPTS pageOpts;
static const INST_OPTS *givenOpts;
static int firstOn[W95_CHOICES];    /* as the first plan had them */
static int cmPick = -1;             /* the page's Thunderbolt box, -1 not changed */
static int cmThere;
static int netThere;
static INST_TBNET nativeNet;
static const char netInf95[] = "rdcun95.inf";
static const char netImage95[] = "rdcun95.sys";
static char cmModels[65536]; /* the package INF, empty without a package */
/* The give-back at an update (design record 0061, section 6.1): each
 * controller's W95_GB_*, and whether rdcuxhcw.inf's and rdcuehcw.inf's
 * copies and images go in this run. */
static int gbAct[W95_MAX_CTLS];
static int gbInf[2];
static int gbAny;

static W95_REC rec;
static int recState;                /* uninstall: 1 read, 0 none, -1 bad   */
static int unPlanHeld;
static int unByName;                /* uninstall: the record was unavailable */

/* One package INF the Windows 95 route puts in INF\OTHER, and this run's
 * copy of it (design record 0071, section 8): its name, the package's hash
 * of it (the current package's bytes), and whether the copy was put in
 * place and read back as those bytes. The update's cleanup deletes an older
 * copy of an INF only where that INF's own replacement succeeded, and tells
 * an older copy from the new one by the package's hash, never the record's
 * order. */
typedef struct W95_INF_NEW {
    char name[16];
    char hash[65];
    int ok;
} W95_INF_NEW;

/* Every staged INF needs a replacement result for old-copy cleanup. */
static W95_INF_NEW infNew[sizeof(infName) / sizeof(infName[0]) +
                          sizeof(clsInfName) / sizeof(clsInfName[0]) +
                          sizeof(mscInfName) / sizeof(mscInfName[0]) +
                          W95_AUDIO_FILES - W95_AUDIO_IMAGES];
static int nInfNew;

static const W95_INF_NEW *inf_new(const char *name)
{
    int i;

    for (i = 0; i < nInfNew; i++) {
        if (_stricmp(infNew[i].name, name) == 0) {
            return &infNew[i];
        }
    }
    return NULL;
}

/* ---- output ----------------------------------------------------------------- */

static void say(const char *fmt, ...)
{
    char buf[2048];
    va_list ap;

    va_start(ap, fmt);
    _vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
    va_end(ap);
    buf[sizeof(buf) - 1] = '\0';
    ops->Out(buf);
}

static void reject(const char *fmt, ...)
{
    char buf[2048];
    va_list ap;

    va_start(ap, fmt);
    _vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
    va_end(ap);
    buf[sizeof(buf) - 1] = '\0';
    (ops->Refuse != NULL ? ops->Refuse : ops->Out)(buf);
}

static void note(const char *fmt, ...)
{
    char buf[2048];
    va_list ap;

    va_start(ap, fmt);
    _vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
    va_end(ap);
    buf[sizeof(buf) - 1] = '\0';
    ops->Log(buf);
}

void inst_w95_start(const INST_W95_OPS *o)
{
    ops = o;
    unPlanHeld = 0;
    givenOpts = NULL;
    cmPick = -1;
    {
        int s;

        for (s = 0; s < INST_SETS; s++) {
            setOn[s] = 1;
            setPick[s] = -1;
        }
    }
}

/* ---- small reads --------------------------------------------------------------- */

static void join(char *out, size_t cap, const char *a, const char *b)
{
    size_t n = strlen(a);

    inst_copy(out, a, cap);
    if (n > 0 && a[n - 1] != '\\' && n + 1 < cap) {
        strcat(out, "\\");
    }
    if (strlen(out) + strlen(b) < cap) {
        strcat(out, b);
    } else {
        out[0] = '\0';
    }
}

/* The package-relative path of the file name for Windows 95 (maintainers:
 * "95\ and nt3-4\ (Recommended)"): the row of instPkgFiles for the 95
 * family, a class file's USBDRV\<class>\95\ path as it stands and any
 * other under 95\; a name the table does not hold, under 95\. The result
 * stays valid for the next few calls (messages name several). */
static const char *rel95(const char *name)
{
    static char ring[8][W95_PATH];
    static unsigned next;
    const char *rel = inst_pkg_rel(INST_FAM_95, name);
    char *out = ring[next++ & 7];

    if (rel != NULL && inst_starts(rel, "USBDRV\\")) {
        join(out, W95_PATH, "", rel);
    } else {
        join(out, W95_PATH, W95_FOLDER, rel != NULL ? rel : name);
    }
    return out;
}

/* The full path of the file name in the package. */
static void src95(char *out, size_t cap, const char *name)
{
    join(out, cap, root, rel95(name));
}

static int absent(DWORD e)
{
    return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
}

/* 1 there, 0 not there, -1 not read (a folder by that name included). */
static int file_state(const char *path)
{
    DWORD a = GetFileAttributesA(path);

    if (a != 0xFFFFFFFFUL) {
        return (a & FILE_ATTRIBUTE_DIRECTORY) ? -1 : 1;
    }
    return absent(GetLastError()) ? 0 : -1;
}

/* The file's bytes, whole; NULL where it cannot be read. */
static unsigned char *file_bytes(const char *path, DWORD *size)
{
    HANDLE h;
    DWORD n;
    DWORD got = 0;
    unsigned char *buf;

    *size = 0;
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return NULL;
    }
    n = GetFileSize(h, NULL);
    if (n == 0xFFFFFFFFUL || n > 0x4000000UL) {
        CloseHandle(h);
        return NULL;
    }
    buf = (unsigned char *)malloc((size_t)n + 1);
    if (buf != NULL && (!ReadFile(h, buf, n, &got, NULL) || got != n)) {
        free(buf);
        buf = NULL;
    }
    CloseHandle(h);
    if (buf != NULL) {
        buf[n] = 0;
        *size = n;
    }
    return buf;
}

/* The SHA-256 of a file, 64 lower-case hex digits; 0 not read. */
static int file_hash(const char *path, char hex[65], DWORD *size)
{
    DWORD n;
    unsigned char *b = file_bytes(path, &n);

    hex[0] = '\0';
    if (b == NULL) {
        return 0;
    }
    inst_sha256(b, (size_t)n, hex);
    free(b);
    if (size != NULL) {
        *size = n;
    }
    return 1;
}

typedef DWORD (WINAPI *PFN_W95_GFVIS)(LPCSTR, LPDWORD);
typedef BOOL (WINAPI *PFN_W95_GFVI)(LPCSTR, DWORD, DWORD, LPVOID);
typedef BOOL (WINAPI *PFN_W95_VQV)(LPCVOID, LPCSTR, LPVOID *, PUINT);

/* A version resource's string of the first translation it lists. */
static int ver_string(PFN_W95_VQV vqv, void *buf, const char *name, char *out,
                      size_t cap)
{
    WORD *tr;
    UINT len = 0;
    char key[96];
    char *s;

    out[0] = '\0';
    if (!vqv(buf, "\\VarFileInfo\\Translation", (LPVOID *)&tr, &len) ||
        len < 4) {
        return 0;
    }
    sprintf(key, "\\StringFileInfo\\%04x%04x\\%s", tr[0], tr[1], name);
    if (!vqv(buf, key, (LPVOID *)&s, &len) || len == 0) {
        return 0;
    }
    inst_copy(out, s, cap);
    return 1;
}

/* usbd.sys's version and whether its version resource is this project's
 * (design record 0024, section 8: company, internal name and original
 * name, all three); version.dll looked up at run time. */
static void usbd_read(const char *path, W95_USBD_SEEN *s)
{
    HMODULE ver;
    PFN_W95_GFVIS gfvis;
    PFN_W95_GFVI gfvi;
    PFN_W95_VQV vqv;
    VS_FIXEDFILEINFO *fi;
    UINT len;
    DWORD dummy;
    DWORD n;
    void *buf;
    char company[96];
    char internal[64];
    char original[64];

    memset(s, 0, sizeof(*s));
    s->State = file_state(path);
    if (s->State <= 0) {
        return;
    }
    ver = inst_sys_load("version.dll");
    if (ver == NULL) {
        return;
    }
    gfvis = (PFN_W95_GFVIS)GetProcAddress(ver, "GetFileVersionInfoSizeA");
    gfvi = (PFN_W95_GFVI)GetProcAddress(ver, "GetFileVersionInfoA");
    vqv = (PFN_W95_VQV)GetProcAddress(ver, "VerQueryValueA");
    n = (gfvis != NULL && gfvi != NULL && vqv != NULL) ?
        gfvis(path, &dummy) : 0;
    buf = n != 0 ? malloc(n) : NULL;
    if (buf != NULL && gfvi(path, 0, n, buf)) {
        if (vqv(buf, "\\", (LPVOID *)&fi, &len) &&
            len >= sizeof(VS_FIXEDFILEINFO)) {
            s->Version[0] = (INST_U32)(fi->dwFileVersionMS >> 16);
            s->Version[1] = (INST_U32)(fi->dwFileVersionMS & 0xFFFFUL);
            s->Version[2] = (INST_U32)(fi->dwFileVersionLS >> 16);
            s->Version[3] = (INST_U32)(fi->dwFileVersionLS & 0xFFFFUL);
            s->VersionRead = 1;
        }
        s->Ours = ver_string(vqv, buf, "CompanyName", company,
                             sizeof(company)) &&
                  ver_string(vqv, buf, "InternalName", internal,
                             sizeof(internal)) &&
                  ver_string(vqv, buf, "OriginalFilename", original,
                             sizeof(original)) &&
                  inst_w95_usbd_names(company, internal, original);
    }
    free(buf);
    FreeLibrary(ver);
}

/* A registry value of an open key as text: 1 read, 0 absent, -1 not
 * read. REG_SZ, or REG_BINARY where the configuration manager keeps a
 * string so. */
static int w95_reg_text(HKEY k, const char *name, char *out, size_t cap)
{
    DWORD type = 0;
    DWORD n = (DWORD)cap;
    LONG e;

    out[0] = '\0';
    e = RegQueryValueExA(k, name, NULL, &type, (LPBYTE)out, &n);
    if (e != ERROR_SUCCESS) {
        out[0] = '\0';
        return absent((DWORD)e) ? 0 : -1;
    }
    if ((type != REG_SZ && type != REG_BINARY) ||
        !inst_reg_terminate(out, n, (DWORD)cap)) {
        out[0] = '\0';
        return -1;
    }
    return 1;
}

/* A DWORD the configuration manager keeps as four bytes of REG_BINARY
 * (or a REG_DWORD): 1 read. */
static int w95_reg_num(HKEY k, const char *name, unsigned long *v)
{
    BYTE b[8];
    DWORD type = 0;
    DWORD n = sizeof(b);

    *v = 0;
    if (RegQueryValueExA(k, name, NULL, &type, b, &n) != ERROR_SUCCESS ||
        n != 4 || (type != REG_BINARY && type != REG_DWORD)) {
        return 0;
    }
    *v = (unsigned long)b[0] | ((unsigned long)b[1] << 8) |
         ((unsigned long)b[2] << 16) | ((unsigned long)b[3] << 24);
    return 1;
}

/* ---- the controllers ----------------------------------------------------------- */

/* One devnode's Enum key, as Windows 95 keeps it: its ids (comma lists),
 * its description and its Driver value; then its driver key's NTMPDriver
 * (the image WINWDM.386 loads) or DevLoader. 1 read; 0 no Enum entry of
 * that id; -1 a read failed. *classOnly: the ids give the USB class
 * without its programming interface (inst_w95_class_only). */
static int ctl_read(W95_CTL *c, int *classOnly)
{
    char path[INST_ID_CHARS + 16];
    char hw[1024];
    char compat[1024];
    size_t hwBytes;
    size_t compatBytes;
    char drv[INST_DRIVER_BYTES];
    char drvPath[INST_DRIVER_PATH_CHARS];
    char image[64];
    char loader[260];
    char file[W95_PATH];
    char *dot;
    HKEY k;
    int r;
    int s;
    LONG e;

    *classOnly = 0;
    inst_copy(path, "Enum\\", sizeof(path));
    strcat(path, c->Id);
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k);
    if (e != ERROR_SUCCESS) {
        return absent((DWORD)e) ? 0 : -1;
    }
    if (w95_reg_text(k, "HardwareID", hw, sizeof(hw) - 1) < 0 ||
        w95_reg_text(k, "CompatibleIDs", compat, sizeof(compat) - 1) < 0 ||
        (r = w95_reg_text(k, "Driver", drv, sizeof(drv))) < 0) {
        RegCloseKey(k);
        return -1;
    }
    w95_reg_text(k, "DeviceDesc", c->Desc, sizeof(c->Desc));
    RegCloseKey(k);
    hwBytes = inst_ids_split(hw, sizeof(hw));
    compatBytes = inst_ids_split(compat, sizeof(compat));
    c->Facts.Type = inst_w95_type(hw, hwBytes, compat, compatBytes);
    /* Question 1333: the class alone, its type read later by the helper. */
    *classOnly = inst_w95_class_only(hw, hwBytes, compat, compatBytes);
    /* Both lists kept as one, for the INF's models (inst_w95_inf_names);
     * an empty list adds nothing. */
    c->IdsBytes = 0;
    if (hwBytes > 1 && hwBytes - 1 < sizeof(c->Ids)) {
        memcpy(c->Ids, hw, hwBytes - 1);
        c->IdsBytes = hwBytes - 1;
    }
    if (compatBytes > 1 && c->IdsBytes + compatBytes <= sizeof(c->Ids)) {
        memcpy(c->Ids + c->IdsBytes, compat, compatBytes);
        c->IdsBytes += compatBytes;
    } else if (c->IdsBytes + 1 <= sizeof(c->Ids)) {
        c->Ids[c->IdsBytes++] = '\0';
    }
    if (c->Facts.Type == STK_T_NONE && !*classOnly && cmModels[0]) {
        int match = inst_w95_inf_names(cmModels, "Cm.Dev", c->Ids,
                                        c->IdsBytes);
        if (match < 0) {
            return -1;
        }
        if (match) {
            c->Facts.Type = W95_T_CM;
        }
    }
    c->Facts.HasDriver = r > 0 && drv[0] != '\0';
    c->Facts.FileState = 1;
    c->DevLoader[0] = '\0';
    c->Service[0] = '\0';
    if (!c->Facts.HasDriver) {
        return 1;
    }
    if (!inst_driver_key_path(drvPath, sizeof(drvPath), 0, drv)) {
        return -1;
    }
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, drvPath, 0, KEY_READ, &k);
    if (e != ERROR_SUCCESS) {
        if (!absent((DWORD)e)) {
            return -1;
        }
        c->Facts.KeyGone = 1;
        return 1;
    }
    /* The value whole, whatever the image below is; a read that fails
     * stops the run. */
    if (w95_reg_text(k, "DevLoader", loader, sizeof(loader)) < 0) {
        RegCloseKey(k);
        return -1;
    }
    inst_copy(c->DevLoader, loader, sizeof(c->DevLoader));
    r = w95_reg_text(k, "NTMPDriver", image, sizeof(image));
    if (r > 0 && image[0] != '\0') {
        /* WINWDM.386 loads it from SYSTEM32\DRIVERS, then SYSTEM. */
        join(file, sizeof(file), winDir, "SYSTEM32\\DRIVERS");
        join(file, sizeof(file), file, image);
        s = file_state(file);
        if (s == 0) {
            join(file, sizeof(file), winDir, "SYSTEM");
            join(file, sizeof(file), file, image);
            s = file_state(file);
        }
        c->Facts.FileState = s;
        dot = strrchr(image, '.');
        if (dot != NULL && dot != image) {
            *dot = '\0';
        }
        inst_copy(c->Service, image, sizeof(c->Service));
        /* The lost-record uninstall needs no package to find our NHI. */
        if (_stricmp(image, "rdcucm") == 0) {
            c->Facts.Type = W95_T_CM;
        }
    } else if (r == 0 && w95_reg_text(k, "DevLoader", image, sizeof(image)) > 0) {
        inst_copy(c->Service, image, sizeof(c->Service));
    } else if (r < 0) {
        RegCloseKey(k);
        return -1;
    }
    RegCloseKey(k);
    return 1;
}

/* The devnodes the configuration manager has now (HKEY_DYN_DATA's
 * Config Manager\Enum, each with its HardWareKey, Status and Problem):
 * every PCI one that is a USB host controller by its ids, or by the class
 * its ids give and the programming interface the helper reads (question
 * 1333). 1 read whole; 0 said. */
static int types_read(const int pending[W95_MAX_CTLS]);

static int scan(void)
{
    HKEY parent;
    HKEY k;
    char name[64];
    char id[INST_ID_CHARS];
    DWORD n;
    DWORD i;
    LONG e;
    int bad = 0;
    int classOnly;
    static int pending[W95_MAX_CTLS];
    static W95_CTL c;

    nCtl = 0;
    e = RegOpenKeyExA(HKEY_DYN_DATA, "Config Manager\\Enum", 0, KEY_READ,
                      &parent);
    if (e != ERROR_SUCCESS) {
        reject("The configuration manager's list of devices could not be read "
            "(%ld): nothing is\nchanged.\n", (long)e);
        return 0;
    }
    for (i = 0;; i++) {
        if (ops->Waiting != NULL &&
            !ops->Waiting(INST_WAIT_POINT, 0, 0, NULL)) {
            RegCloseKey(parent);
            return 0;
        }
        n = sizeof(name);
        e = RegEnumKeyExA(parent, i, name, &n, NULL, NULL, NULL, NULL);
        if (e == ERROR_NO_MORE_ITEMS) {
            break;
        }
        if (e != ERROR_SUCCESS || i > 4096) {
            bad++;
            break;
        }
        if (RegOpenKeyExA(parent, name, 0, KEY_READ, &k) != ERROR_SUCCESS) {
            bad++;
            continue;
        }
        memset(&c, 0, sizeof(c));
        if (w95_reg_text(k, "HardWareKey", id, sizeof(id)) <= 0) {
            /* A devnode with no key of its own (the root) names no
             * controller. */
            RegCloseKey(k);
            continue;
        }
        if (_strnicmp(id, "PCI\\", 4) != 0) {
            RegCloseKey(k);
            continue;
        }
        inst_copy(c.Id, id, sizeof(c.Id));
        c.Facts.Present = 1;
        c.Facts.StatusRead = w95_reg_num(k, "Status", &c.Facts.Status) &&
                             w95_reg_num(k, "Problem", &c.Facts.Problem);
        RegCloseKey(k);
        if (ctl_read(&c, &classOnly) <= 0) {
            note("w95: %s: its Enum or driver key could not be read\n", c.Id);
            bad++;
            continue;
        }
        if (c.Facts.Type == STK_T_NONE && !classOnly) {
            continue;
        }
        if (nCtl >= W95_MAX_CTLS) {
            bad++;
            break;
        }
        /* A class-only one waits for its type (question 1333). */
        pending[nCtl] = c.Facts.Type == STK_T_NONE;
        c.ClassOnly = classOnly;
        ctls[nCtl++] = c;
    }
    RegCloseKey(parent);
    if (bad) {
        reject("%d device entries could not be read: nothing is changed.\n",
            bad);
        return 0;
    }
    return types_read(pending);
}

/* Question 1333: the type of each controller whose ids give the class
 * alone, read by the helper's pciread job; then every controller
 * classified and its INF's models read (inst_w95_inf_names). Any read
 * that fails stops the run before any change, under /list too, as
 * question 1328 requires of the controllers' reading. 1 read whole; 0
 * said. */
static int types_read(const int pending[W95_MAX_CTLS])
{
    char detail[256];
    unsigned char *inf[W95_INFS];
    DWORD infBytes;
    INST_U32 config;
    int need = 0;
    int keep = 0;
    int bad = 0;
    int verdict;
    int t;
    int i;
    int k;

    for (i = 0; i < nCtl; i++) {
        need |= pending[i];
    }
    if (need) {
        /* The helper writes its job, result and marker files; the run's
         * guard is held for them even under /list, which otherwise takes
         * none (rdcu_inst_w95w.c, inst_w95_read). */
        if (ops->Opts->List && !ops->Guard()) {
            return 0;
        }
        if (!ops->HelperReady()) {
            say("The helper RDCUDI.EXE does not work here, so the type of "
                "a USB controller\ncannot be read: nothing is changed.\n");
            return 0;
        }
    }
    for (i = 0; i < nCtl; i++) {
        if (!pending[i]) {
            continue;
        }
        detail[0] = '\0';
        config = 0;
        verdict = ops->HelperPci(ctls[i].Id, ctls[i].Desc, &config, detail,
                                 sizeof(detail));
        t = verdict == W95_DI_V_READ ? inst_w95_config_type(config) :
            W95_PCI_NOT_USB;
        note("w95: %s: pciread %d (%s), offset 08h 0x%08lX, type %d\n",
             ctls[i].Id, verdict, detail[0] ? detail : "-",
             (unsigned long)config, t);
        if (ops->HelperStopped()) {
            /* Its end not seen (an END line and no exit), or a cancel: no
             * later job, so nothing is changed in this run at all. */
            say("The helper is not used again in this run (after reading "
                "%s): nothing is\nchanged.\n", ctls[i].Id);
            return 0;
        }
        if (verdict != W95_DI_V_READ || t == W95_PCI_NOT_USB) {
            say("The type of the USB controller %s could not be read (%s%s%s): "
                "nothing is\nchanged.\n", ctls[i].Id,
                verdict == W95_DI_V_READ ? "its class is not USB's" :
                inst_di_verdict_text(verdict),
                detail[0] ? ": " : "", detail);
            return 0;
        }
        ctls[i].Facts.Type = t;
    }
    /* The package's INFs, read once for the models of every controller;
     * not by the uninstall, which installs nothing and may run with no
     * package (question 1330's lost record). */
    inf[0] = NULL;
    inf[1] = NULL;
    inf[2] = NULL;
    for (k = 0; k < W95_INFS && !ops->Opts->Uninstall; k++) {
        if (k == 2 && !cmThere) {
            continue;
        }
        inf[k] = file_bytes(infSrc[k], &infBytes);
        if (inf[k] == NULL) {
            say("%s could not be read: nothing is changed.\n", infSrc[k]);
            bad = 1;
        }
    }
    for (i = 0; i < nCtl && !bad; i++) {
        W95_CTL *c = &ctls[i];
        if (c->Facts.Type == STK_T_NONE) {
            /* A USB function of no type this project serves (a device
             * port, or an interface it does not know): no controller. */
            continue;
        }
        k = inst_w95_slot(c->Facts.Type);
        c->Model = (ops->Opts->Uninstall || (k == 2 && !cmThere)) ? 0 :
                   inst_w95_model((const char *)inf[k], c->Facts.Type,
                                  c->ClassOnly, c->Ids, c->IdsBytes);
        if (c->Model < 0) {
            say("%s could not be read as an INF: nothing is changed.\n",
                infSrc[k]);
            bad = 1;
            break;
        }
        inst_w95_classify(c);
        note("w95: controller %s: %s, state %d, owner %d, driver %s, status "
             "0x%08lX, problem %lu, model %d\n", c->Id,
             inst_stk_type_name(c->Facts.Type), c->Ctrl.State, c->Ctrl.Owner,
             c->Service[0] ? c->Service : "-", c->Facts.Status,
             c->Facts.Problem, c->Model);
        ctls[keep++] = *c;
    }
    free(inf[0]);
    free(inf[1]);
    free(inf[2]);
    if (bad) {
        return 0;
    }
    nCtl = keep;
    return 1;
}

/* ---- the read ---------------------------------------------------------------------- */

/* The 95 files alone determine availability (USBDRV\audio\95\ and
 * USBDRV\midi\95\). An older NT-only package has no such payload. Read
 * every file before offering the choice. */
static int audio_read(void)
{
    int count = 0;
    int i;

    audioAvailable = audioSelected = 0;
    for (i = 0; i < W95_AUDIO_FILES; i++) {
        int state;

        src95(audioSrc[i], sizeof(audioSrc[i]), audioName[i]);
        state = file_state(audioSrc[i]);
        if (state < 0 || (state == 1 && !file_hash(audioSrc[i], audioHash[i], NULL))) {
            return 0;
        }
        count += state;
    }
    if (count != 0 && count != W95_AUDIO_FILES) {
        return 0;
    }
    audioAvailable = count == W95_AUDIO_FILES;
    audioSelected = audioAvailable && ops->Opts->Audio;
    return 1;
}

/* The package's 95\ folder, its class folders USBDRV\<class>\95\ and their
 * files; quiet (the uninstall, which needs no package) says nothing of what
 * is missing. 1 whole. */
static int package_read(int quiet)
{
    char self[W95_PATH];
    char dir[W95_PATH];
    char path[W95_PATH];
    DWORD n;
    int i;

    if (GetModuleFileNameA(NULL, self, sizeof(self)) == 0 ||
        !inst_w95_root(self, ops->SelfName, root, sizeof(root))) {
        if (!quiet) {
            reject("Cannot continue: Setup must run from the package's "
                "tools\\rdcuinst\\ folder.\n");
        }
        return 0;
    }
    join(dir, sizeof(dir), root, W95_FOLDER);
    if (!quiet) {
        say("Package: %s\nFolder:  %s\n\n", root, dir);
    }
    cmModels[0] = '\0';
    cmThere = 0;
    for (i = 0; i < W95_INFS; i++) {
        src95(infSrc[i], sizeof(infSrc[i]), infName[i]);
        src95(path, sizeof(path), imgName[i]);
        if (i == 2) {
            int pair = inst_w95_class_pair(file_state(infSrc[i]),
                                           file_state(path));
            if (pair == W95_CLS_NONE) {
                continue;
            }
            cmThere = pair == W95_CLS_CARRY;
        }
        if (file_state(infSrc[i]) != 1 || file_state(path) != 1) {
            if (!quiet) {
                reject("Cannot continue: the package has no %s or %s. "
                    "Unzip the whole package.\n", rel95(infName[i]),
                    rel95(imgName[i]));
            }
            return 0;
        }
        n = GetShortPathNameA(infSrc[i], infShort[i], sizeof(infShort[i]));
        if (n == 0 || n >= sizeof(infShort[i])) {
            if (!quiet) {
                reject("Cannot continue: %s has no short form the helper can "
                    "read.\n", infSrc[i]);
            }
            return 0;
        }
    }
    {
        char inf[W95_PATH];
        int pair;

        src95(inf, sizeof(inf), netInf95);
        src95(path, sizeof(path), netImage95);
        pair = inst_w95_class_pair(file_state(inf), file_state(path));
        netThere = pair == W95_CLS_CARRY;
        if (pair != W95_CLS_CARRY && pair != W95_CLS_NONE) {
            if (!quiet) {
                reject("The Thunderbolt network package is incomplete or unreadable. Nothing has been changed.\n");
            }
            return 0;
        }
        if (!netThere && ops->Opts->TbNet) {
            if (!quiet) {
                reject("/tbnet: this package has no Thunderbolt networking driver for this system.\n");
            }
            return 0;
        }
    }
    src95(pageSrc, sizeof(pageSrc), W95_PAGE);
    if (file_state(pageSrc) != 1) {
        if (!quiet) {
            reject("Cannot continue: the package has no %s. Unzip the "
                "whole package.\n", rel95(W95_PAGE));
        }
        return 0;
    }
    if (cmThere) {
        unsigned char *text;
        DWORD bytes;
        text = file_bytes(infSrc[2], &bytes);
        if (text == NULL || bytes >= sizeof(cmModels) ||
            inst_w95_inf_names((const char *)text, "Cm.Dev", "", 1) < 0) {
            free(text);
            if (!quiet) {
                reject("%s could not be read as an INF: nothing is changed.\n",
                    infSrc[2]);
            }
            return 0;
        }
        memcpy(cmModels, text, bytes);
        cmModels[bytes] = '\0';
        free(text);
    }
    /* The class drivers (design record 0071): each INF and its image are a
     * pair, carried whole or not at all - a part the class build did not
     * make leaves the pair out, but one half alone, or a half that could
     * not be read, is a package fault that stops the run before any
     * change. hidclass.sys is the HID minidriver's class stand-in: where
     * the minidriver is carried it must be too, or the minidriver would be
     * installed with no class driver to load it. */
    for (i = 0; i < (int)(sizeof(clsInfName) / sizeof(clsInfName[0])); i++) {
        int verdict;

        src95(clsInfSrc[i], sizeof(clsInfSrc[i]), clsInfName[i]);
        src95(clsImgSrc[i], sizeof(clsImgSrc[i]), clsImgName[i]);
        if (i == 1) {
            src95(serialPortSrc, sizeof(serialPortSrc), serialPortName);
            verdict = inst_w95_class_triplet(file_state(clsInfSrc[i]),
                                           file_state(clsImgSrc[i]),
                                           file_state(serialPortSrc));
        } else {
            verdict = inst_w95_class_pair(file_state(clsInfSrc[i]),
                                          file_state(clsImgSrc[i]));
        }
        if (verdict == W95_CLS_PARTIAL) {
            if (!quiet && i == 1) {
                reject("The serial set is incomplete or unreadable. Unzip the whole package.\n"
                       "%s\n%s\n%s\n", rel95(clsInfName[i]), rel95(clsImgName[i]),
                       rel95(serialPortName));
            } else if (!quiet) {
                reject("Cannot continue: the package has one of %s and "
                       "%s but not the other, or one could not be read. "
                       "Unzip the whole package.\n", rel95(clsInfName[i]),
                       rel95(clsImgName[i]));
            }
            return 0;
        }
        clsInfThere[i] = verdict == W95_CLS_CARRY;
        note("w95: class %s: %s\n", clsInfName[i],
             clsInfThere[i] ? "carried" : "not carried");
    }
    src95(prnMonSrc, sizeof(prnMonSrc), "rdcuprmn.dll");
    if (inst_w95_class_triplet(file_state(clsInfSrc[2]),
                          file_state(clsImgSrc[2]), file_state(prnMonSrc)) ==
        W95_CLS_PARTIAL) {
        if (!quiet) reject("The printer set is incomplete or unreadable.\n");
        return 0;
    }
    src95(clsExtraSrc, sizeof(clsExtraSrc), clsExtraName);
    clsHid = file_state(clsExtraSrc) == 1;
    if (!inst_w95_hid_extra(clsInfThere[0] ? W95_CLS_CARRY : W95_CLS_NONE,
                            clsHid)) {
        if (!quiet) {
            reject("Cannot continue: the package has the HID minidriver but no "
                "%s. Unzip the whole package.\n", rel95(clsExtraName));
        }
        return 0;
    }
    /* The storage set (design record 0071): its two INFs, its image and its
     * port driver file, all four or none - a part the class build did not
     * make leaves the set out, but some of the four alone, or one that could
     * not be read, is a package fault that stops the run before any change. */
    for (i = 0; i < 2; i++) {
        src95(mscInfSrc[i], sizeof(mscInfSrc[i]), mscInfName[i]);
    }
    src95(mscImgSrc, sizeof(mscImgSrc), mscImgName);
    src95(mscPdrSrc, sizeof(mscPdrSrc), mscPdrName);
    {
        int m = inst_w95_msc_set(file_state(mscInfSrc[0]),
                                 file_state(mscInfSrc[1]),
                                 file_state(mscImgSrc),
                                 file_state(mscPdrSrc));
        if (m == W95_CLS_PARTIAL) {
            if (!quiet) {
                reject("Cannot continue: the package has some but not all of "
                    "%s, %s, %s and %s, or one could not be "
                    "read. Unzip the whole package.\n", rel95(mscInfName[0]),
                    rel95(mscInfName[1]), rel95(mscImgName),
                    rel95(mscPdrName));
            }
            return 0;
        }
        mscThere = m == W95_CLS_CARRY;
        note("w95: storage set: %s\n", mscThere ? "carried" : "not carried");
    }
    src95(usbdSrc, sizeof(usbdSrc), W95_USBD_SRC);
    if (file_state(usbdSrc) != 1) {
        if (!quiet) {
            reject("Cannot continue: the package has no %s. Unzip the "
                "whole package.\n", rel95(W95_USBD_SRC));
        }
        return 0;
    }
    return 1;
}

/* Stop before staging any INF whose hash would not fit in the record. */
static int record_full(void)
{
    say("Cannot continue: the install's record cannot hold every file of "
        "this update beside the older copies still installed. "
        "Uninstall this package first, then run Setup again.\n");
    return 0;
}

/* The companions share an INF. The xHCI box still decides whether a
 * companion install also needs the xHCI INF (question 1873). */
static int w95_skip_xhci_inf(void)
{
    int i;

    /* One updated under the unticked box needs the INF and its record. */
    for (i = 0; i < nCtl; i++) {
        if (ctls[i].Ctrl.Type == STK_T_XHCI && ctls[i].Install) {
            return 0;
        }
    }
    return (first[STK_T_UHCI] || first[STK_T_OHCI] || first[STK_T_EHCI]) &&
           !first[STK_T_XHCI];
}

/* The package's INFs and images by their SHA-256 added to rec's SUM lines
 * (inst_w95_rec_sum, which keeps an earlier install's entry of a name
 * beside this run's). 1 every one read and held. */
static int package_sums(int skipXhci, int serialStage, int hidStage)
{
    char img[W95_PATH];
    char hash[65];
    int i;

    for (i = 0; i < W95_INFS; i++) {
        if ((i == 0 && skipXhci) || (i == 2 && !cmInclude)) {
            continue;
        }
        src95(img, sizeof(img), imgName[i]);
        if (!file_hash(infSrc[i], hash, NULL)) {
            say("%s could not be read. Setup stopped.\n", infSrc[i]);
            return 0;
        }
        if (!inst_w95_rec_sum(&rec, infName[i], hash)) {
            return record_full();
        }
        if (!file_hash(img, hash, NULL)) {
            say("%s could not be read. Setup stopped.\n", img);
            return 0;
        }
        if (!inst_w95_rec_sum(&rec, imgName[i], hash)) {
            return record_full();
        }
    }
    /* The controllers' CopyFiles places this beside the system DLLs. */
    if (!file_hash(pageSrc, hash, NULL)) {
        say("%s could not be read. Setup stopped.\n", pageSrc);
        return 0;
    }
    if (!inst_w95_rec_sum(&rec, W95_PAGE, hash)) {
        return record_full();
    }
    /* The class drivers' INFs and images, by their bytes too, so that the
     * uninstall takes away the copies SETUPX makes of them (design record
     * 0071); a part not carried adds nothing. */
    for (i = 0; i < (int)(sizeof(clsInfName) / sizeof(clsInfName[0])); i++) {
        if (!cls_in(i) || (i == 1 && !serialStage) ||
            (i == 0 && !hidStage)) {
            continue;
        }
        if (!file_hash(clsInfSrc[i], hash, NULL)) {
            say("%s could not be read. Setup stopped.\n", clsInfSrc[i]);
            return 0;
        }
        if (!inst_w95_rec_sum(&rec, clsInfName[i], hash)) {
            return record_full();
        }
        if (!file_hash(clsImgSrc[i], hash, NULL)) {
            say("%s could not be read. Setup stopped.\n", clsImgSrc[i]);
            return 0;
        }
        if (!inst_w95_rec_sum(&rec, clsImgName[i], hash)) {
            return record_full();
        }
    }
    if (serialStage &&
        (!file_hash(serialPortSrc, hash, NULL) ||
         !inst_w95_rec_sum(&rec, serialPortName, hash))) {
        return 0;
    }
    if (cls_in(2)) {
        if (!file_hash(prnMonSrc, hash, NULL) ||
            !inst_w95_rec_sum(&rec, "rdcuprmn.dll", hash)) return 0;
    }
    /* The storage set's files, by their bytes too (design record 0071), so
     * that the uninstall takes away the INFs' copies, the image and the
     * port driver file. */
    if (set_in(INST_SET_STOR)) {
        for (i = 0; i < 2; i++) {
            if (!file_hash(mscInfSrc[i], hash, NULL)) {
                say("%s could not be read. Setup stopped.\n", mscInfSrc[i]);
                return 0;
            }
            if (!inst_w95_rec_sum(&rec, mscInfName[i], hash)) {
                return record_full();
            }
        }
        if (!file_hash(mscImgSrc, hash, NULL)) {
            say("%s could not be read. Setup stopped.\n", mscImgSrc);
            return 0;
        }
        if (!inst_w95_rec_sum(&rec, mscImgName, hash)) {
            return record_full();
        }
        if (!file_hash(mscPdrSrc, hash, NULL)) {
            say("%s could not be read. Setup stopped.\n", mscPdrSrc);
            return 0;
        }
        if (!inst_w95_rec_sum(&rec, mscPdrName, hash)) {
            return record_full();
        }
    }
    return 1;
}

/* The install's place of one recorded package file, by its name: an INF in
 * INF\OTHER, the storage port driver file in SYSTEM\IOSUBSYS, any other (a
 * .sys image) in SYSTEM32\DRIVERS. */
static void sum_path(const char *name, char *out, size_t cap)
{
    const char *dot = strrchr(name, '.');

    if (inst_eq(name, netImage95) || inst_eq(name, serialPortName) || _stricmp(name, "rdcuprmn.dll") == 0 ||
        _stricmp(name, "rdcupg.dll") == 0) {
        join(out, cap, winDir, "SYSTEM");
        join(out, cap, out, name);
    } else if (_stricmp(name, "rdcumsio.pdr") == 0) {
        join(out, cap, winDir, "SYSTEM\\IOSUBSYS");
        join(out, cap, out, name);
    } else if (dot != NULL && _stricmp(dot, ".inf") == 0) {
        join(out, cap, winDir, "INF\\OTHER");
        join(out, cap, out, name);
    } else {
        join(out, cap, winDir, "SYSTEM32\\DRIVERS");
        join(out, cap, out, name);
    }
}

/* The record's SUM lines, pruned at the end of a run and again before an
 * update's files are added (design record 0071, section 8): for each name,
 * a hash is kept only while some installed file has those bytes - the file
 * at the name's install place, a whole file left by put_file, a staged
 * controller image, or a SETUPX copy of an INF in INF\OTHER or INF.
 * A hash held nowhere is retired, so the record does not
 * grow with each update and still names every copy the uninstall is to take
 * away. An unreadable install-place file, put_file recovery copy or INF
 * copy, or an incomplete INF listing, keeps every hash of the name
 * (inst_w95_rec_sum_keep). */
static void sums_prune(void)
{
    char dir[W95_PATH];
    char path[W95_PATH];
    char hash[65];
    char atHash[65];
    char tmpHash[65];
    char names[W95_SUM_MAX][16];
    char copyHash[W95_SUM_MAX][65];
    const char *copy[W95_SUM_MAX];
    int n = 0;
    int i;
    int j;
    int k;
    int copyCount;
    int read;
    int listed;

    for (i = 0; i < rec.SumCount; i++) {
        for (j = 0; j < n; j++) {
            if (_stricmp(names[j], rec.SumName[i]) == 0) {
                break;
            }
        }
        if (j == n && n < W95_SUM_MAX) {
            inst_copy(names[n++], rec.SumName[i], sizeof(names[0]));
        }
    }
    for (j = 0; j < n; j++) {
        const char *dot;
        const char *staged = NULL;
        int isInf;

        /* The legacy HID row is retired only after its removal check. */
        if (inst_eq(names[j], clsExtraName)) continue;
        copyCount = 0;
        listed = 1;
        dot = strrchr(names[j], '.');
        isInf = dot != NULL && _stricmp(dot, ".inf") == 0;
        sum_path(names[j], path, sizeof(path));
        read = file_state(path);
        if (read == 1 && !file_hash(path, atHash, NULL)) {
            read = -1;          /* there, but its bytes could not be read */
        }
        /* Keep the hashes of whole files left behind by put_file if the
         * run stopped before or between its renames. */
        inst_copy(dir, path, sizeof(dir));
        {
            char *dot = strrchr(dir, '.');
            static const char *const extensions[] = {".RD~", ".RD$"};

            if (dot != NULL && strchr(dot, '\\') == NULL) {
                for (k = 0; k < 2; k++) {
                    int state;

                    strcpy(dot, extensions[k]);
                    state = file_state(dir);
                    if (state < 0 || (state == 1 && !file_hash(dir, hash, NULL))) {
                        read = -1;
                    } else if (state == 1 &&
                               inst_w95_rec_ours_as(&rec, names[j], hash)) {
                        inst_copy(copyHash[copyCount], hash,
                                  sizeof(copyHash[0]));
                        copy[copyCount] = copyHash[copyCount];
                        copyCount++;
                    }
                }
                /* SETUPX can leave the controller image here until the
                 * next start. Only readable bytes can tie it to the SUM. */
                if (_stricmp(names[j], "rdcuxhci.sys") == 0 ||
                    _stricmp(names[j], "rdcuehci.sys") == 0) {
                    strcpy(dot, ".TMP");
                    if (file_state(dir) == 1 && file_hash(dir, tmpHash, NULL)) {
                        staged = tmpHash;
                    }
                }
            }
        }
        if (isInf) {
            for (k = 0; k < 2; k++) {
                WIN32_FIND_DATAA fd;
                HANDLE f;
                DWORD e;

                join(dir, sizeof(dir), winDir, k == 0 ? "INF\\OTHER" : "INF");
                join(path, sizeof(path), dir, "*.INF");
                f = FindFirstFileA(path, &fd);
                if (f == INVALID_HANDLE_VALUE) {
                    e = GetLastError();
                    if (e != ERROR_FILE_NOT_FOUND &&
                        e != ERROR_PATH_NOT_FOUND &&
                        e != ERROR_NO_MORE_FILES) {
                        listed = 0;     /* the folder could not be listed */
                    }
                    continue;
                }
                for (;;) {
                    if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                        join(path, sizeof(path), dir, fd.cFileName);
                        if (!file_hash(path, hash, NULL)) {
                            listed = 0; /* a copy could not be read */
                        } else if (inst_w95_rec_ours_as(&rec, names[j], hash)) {
                            int idx;
                            for (idx = 0; idx < copyCount; idx++) {
                                if (_stricmp(copyHash[idx], hash) == 0) {
                                    break;
                                }
                            }
                            if (idx == copyCount && copyCount < W95_SUM_MAX) {
                                inst_copy(copyHash[copyCount], hash,
                                          sizeof(copyHash[0]));
                                copy[copyCount] = copyHash[copyCount];
                                copyCount++;
                            }
                        }
                    }
                    if (!FindNextFileA(f, &fd)) {
                        if (GetLastError() != ERROR_NO_MORE_FILES) {
                            listed = 0; /* the listing did not reach its end */
                        }
                        break;
                    }
                }
                FindClose(f);
            }
        }
        inst_w95_rec_sum_keep(&rec, names[j], read, read == 1 ? atHash : NULL,
                              listed, copy, copyCount, staged);
    }
}

/* An update deletes the older copies of the package's INFs that SETUPX left
 * under another name in INF or INF\OTHER (design record 0071, section 8): a
 * file whose bytes are a recorded hash of this project's own INF that is
 * not the current package's hash for that INF (the hash this run computed
 * from the package's file), with its .PNF, as the uninstall deletes such
 * copies. An INF's older copies are deleted only where that INF's own
 * replacement copy was put in place and read back as the package's bytes,
 * so a replacement that failed keeps every older copy and its hash, and the
 * run reports the failure. The hash is retired by the run's end-of-run
 * prune once no file holds those bytes; a delete that fails leaves the
 * file, and the prune keeps the hash. */
static void remove_older_infs(void)
{
    char dir[W95_PATH];
    char find[W95_PATH];
    char path[W95_PATH];
    char pnf[W95_PATH];
    char hash[65];
    char name[16];
    int k;
    int i;

    for (k = 0; k < 2; k++) {
        WIN32_FIND_DATAA fd;
        HANDLE f;

        join(dir, sizeof(dir), winDir, k == 0 ? "INF\\OTHER" : "INF");
        join(find, sizeof(find), dir, "*.INF");
        f = FindFirstFileA(find, &fd);
        if (f == INVALID_HANDLE_VALUE) {
            continue;
        }
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                continue;
            }
            join(path, sizeof(path), dir, fd.cFileName);
            if (!file_hash(path, hash, NULL)) {
                continue;       /* not read: left, its hash kept */
            }
            /* The name whose recorded hash these bytes are; a copy whose
             * bytes are no recorded hash of this project's, or an older
             * copy of an INF whose replacement is not in place, is left. */
            name[0] = '\0';
            for (i = 0; i < rec.SumCount; i++) {
                if (inst_w95_rec_ours_as(&rec, rec.SumName[i], hash)) {
                    inst_copy(name, rec.SumName[i], sizeof(name));
                    break;
                }
            }
            /* Serial adapters can still name an older SetupX alias. Keep
             * that copy and its receipt until their uninstall. */
            if (_stricmp(name, clsInfName[1]) == 0) {
                continue;
            }
            {
                /* The Windows 95 storage-unit INF used to share the
                 * Windows 98 name. Retire its recorded copies only
                 * after the Windows 95 replacement is installed. */
                const W95_INF_NEW *nw = inf_new(
                    _stricmp(name, "rdcumsio.inf") == 0 ? mscInfName[1] : name);

                if (nw == NULL ||
                    !inst_w95_rec_sum_remove(&rec, name, nw->hash, nw->ok,
                                             hash)) {
                    continue;
                }
            }
            SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
            if (!DeleteFileA(path)) {
                say("%s: an older copy of this package's INF could not be "
                    "removed (error %lu): delete it after the restart.\n",
                    path, (unsigned long)GetLastError());
                continue;
            }
            say("%s: removed (an older copy of this package's INF)\n", path);
            ops->Changed();
            if (inst_other_pnf(path, pnf, sizeof(pnf))) {
                SetFileAttributesA(pnf, FILE_ATTRIBUTE_NORMAL);
                if (DeleteFileA(pnf)) {
                    ops->Changed();
                }
            }
        } while (FindNextFileA(f, &fd));
        FindClose(f);
    }
}

/* The value gate's env for Windows 95 (task 19.4; record 0066, section 11). */
static void w95_env(INST_ENV *e)
{
    memset(e, 0, sizeof(*e));
    e->Nt = 0;
    e->Major = 4;
    e->Minor = 0;
    e->Arch = INST_ARCH_X86;
}

/* The /set values, validated before any change (task 19.4): each a value
 * the drivers read on Windows 95. 1 all good, 0 said. */
static int set_check(const INST_OPTS *o)
{
    INST_ENV env;
    int k;

    w95_env(&env);
    for (k = 0; k < o->SetCount; k++) {
        const INST_VALUE *v = &instValues[o->SetIndex[k]];
        if (!inst_value_allowed(o->SetIndex[k], &env, o->SetValue[k])) {
            reject("Cannot continue: /set %s=%lu does not apply on Windows 95.\n"
                "Nothing has been changed.\n", v->Name,
                (unsigned long)o->SetValue[k]);
            return 0;
        }
    }
    return 1;
}

int inst_w95_read(void)
{
    const INST_OPTS *o = ops->Opts;
    char path[W95_PATH];
    char text[1024];
    W95_USBD_SEEN pkg;
    UINT r;
    int v;
    int i;

    /* Task 19.4: the /set values, refused before any change where a driver
     * does not read one here. */
    if (!set_check(o)) {
        return INST_EXIT_REFUSED;
    }
    /* The switches were held to the route's (inst_w95_switches) when it
     * was taken. */
    r = GetWindowsDirectoryA(winDir, sizeof(winDir));
    if (r == 0 || r >= sizeof(winDir)) {
        reject("Cannot continue: the Windows folder could not be read.\n");
        return INST_EXIT_REFUSED;
    }
    if (o->Dir[0] != '\0') {
        note("w95: /dir %s is not used: the route reads %s\\ and the class "
             "folders' 95\\\n", o->Dir, W95_FOLDER);
    }
    if (!o->Uninstall) {
        if (!package_read(0)) {
            return INST_EXIT_REFUSED;
        }
        if (!audio_read()) {
            reject("The USB audio and MIDI set is incomplete or unreadable.\n");
            return INST_EXIT_REFUSED;
        }
        if (o->Audio && !audioAvailable) {
            reject("/audio: this package has no hosted USB audio and MIDI set.\n");
            return INST_EXIT_REFUSED;
        }
        if (!ops->PfwRead(root, &pfwPresent)) {
            return INST_EXIT_REFUSED;
        }
    }
    if (!o->List && !ops->Guard()) {
        return INST_EXIT_REFUSED;
    }
    if (o->Uninstall) {
        return -1;
    }
    /* Question 1194: the supplement, by its NTKERN.VXD in the VMM32
     * folder, before anything else is read. */
    join(path, sizeof(path), winDir, "SYSTEM\\VMM32\\NTKERN.VXD");
    v = inst_w95_supp(file_state(path));
    note("w95: supplement: %s: verdict %d\n", path, v);
    if (v != W95_SUPP_NONE) {
        inst_w95_supp_text(v, path, text, sizeof(text));
        reject("%s", text);
        return INST_EXIT_REFUSED;
    }
    /* usbd.sys (design record 0024, section 8), decided once. */
    usbd_read(usbdSrc, &pkg);
    if (!pkg.VersionRead || !pkg.Ours) {
        reject("Cannot continue: the package's %s is not this project's "
            "usbd.sys (its version\nresource could not be read as "
            "such).\n", rel95(W95_USBD_SRC));
        return INST_EXIT_REFUSED;
    }
    memcpy(usbdPkgVer, pkg.Version, sizeof(usbdPkgVer));
    join(usbdPath[0], sizeof(usbdPath[0]), winDir, "SYSTEM32\\DRIVERS");
    join(usbdPath[0], sizeof(usbdPath[0]), usbdPath[0], W95_USBD_NAME);
    join(usbdPath[1], sizeof(usbdPath[1]), winDir, "SYSTEM");
    join(usbdPath[1], sizeof(usbdPath[1]), usbdPath[1], W95_USBD_NAME);
    for (i = 0; i < 2; i++) {
        usbd_read(usbdPath[i], &usbdSeen[i]);
        note("w95: %s: state %d, ours %d, version %lu.%lu.%lu.%lu\n",
             usbdPath[i], usbdSeen[i].State, usbdSeen[i].Ours,
             (unsigned long)usbdSeen[i].Version[0],
             (unsigned long)usbdSeen[i].Version[1],
             (unsigned long)usbdSeen[i].Version[2],
             (unsigned long)usbdSeen[i].Version[3]);
    }
    usbdHow = inst_w95_usbd(usbdSeen, usbdPkgVer, &usbdWhere);
    v = scan();
    if (!v) {
        return INST_EXIT_REFUSED;
    }
    return -1;
}

/* ---- the plan ------------------------------------------------------------------------ */

static int record_read(int take);
static int uninstall_plan(int take);
static int net_plan95(int answer, INST_TBNET *plan);

static int cm_stage_only(void)
{
    /* Stage the INF and image for Plug and Play when the NHI appears. */
    return cmInclude && cmBox.Count == 0;
}

/* 1 where the file at path is not whole and of source's bytes. */
static int class_file_owed(const char *source, const char *path)
{
    char have[65], want[65];

    return file_state(path) != 1 || !file_hash(path, have, NULL) ||
           !file_hash(source, want, NULL) || _stricmp(have, want) != 0;
}

/* A serial set left out or left partial by an earlier run, as by an
 * earlier release with rdc-winwdm 1.5, is work for this one where a controller of this
 * project's is installed. */
static int serial_owed(void)
{
    const char *src[3];
    char path[W95_PATH];
    int i;

    for (i = 0; i < nCtl && ctls[i].Ctrl.Owner != STK_O_OURS; i++) {
    }
    if (i == nCtl || !cls_in(1)) {
        return 0;
    }
    src[0] = clsInfSrc[1];
    src[1] = clsImgSrc[1];
    src[2] = serialPortSrc;
    for (i = 0; i < 3; i++) {
        if (i == 0) {
            join(path, sizeof(path), winDir, "INF\\OTHER");
            join(path, sizeof(path), path, clsInfName[1]);
        } else {
            sum_path(i == 1 ? clsImgName[1] : serialPortName, path, sizeof(path));
        }
        if (class_file_owed(src[i], path)) return 1;
    }
    return 0;
}

static int net_cm_available(void)
{
    int i;

    if (cmBox.Ours != 0 || cm_stage_only()) {
        return 1;
    }
    for (i = 0; i < nCtl; i++) {
        if (ctls[i].Ctrl.Type == W95_T_CM && ctls[i].Install) {
            return 1;
        }
    }
    return 0;
}

static int net_cm_required(void)
{
    if (ops->Opts->TbNet) {
        if ((!ops->Opts->Thunderbolt && cmBox.Ours == 0) ||
            (cmThere && !net_cm_available())) {
            reject("/tbnet requires /thunderbolt or an installed connection manager.\n");
            return 0;
        }
        if (!cmThere) {
            reject("/tbnet requires the connection manager from this package.\n");
            return 0;
        }
    }
    return 1;
}

static const char retiredNetInf[] = "rdcunetw.inf";
static const char retiredNetImage[] = "rdcunet.sys";
#define RETIRED_NET_VALUE "RdcUsbCmNet"

static int native_net_recorded(void)
{
    int i;

    for (i = 0; i < rec.SumCount; i++) {
        if (inst_eq(rec.SumName[i], netInf95)) {
            return 1;
        }
    }
    return 0;
}

static int retired_net_recorded(void)
{
    int i;

    if (rec.NetSet) {
        return 1;
    }
    if (native_net_recorded()) {
        return 0;
    }
    if (inst_w95_rec_has_set(&rec, RETIRED_NET_VALUE)) {
        return 1;
    }
    for (i = 0; i < rec.SumCount; i++) {
        if (inst_eq(rec.SumName[i], retiredNetInf) ||
            inst_eq(rec.SumName[i], retiredNetImage)) {
            return 1;
        }
    }
    return 0;
}

static int w95_read_back(HKEY k, const char *name, DWORD type,
                          const void *data, DWORD size);

/* Read the same StaticVxD that admits the hosted install. Only an
 * absolute, checked path can supply the library's folder. */
static int hid_target(char *path)
{
    char image[WWDM_PATH];
    char *base;
    size_t prefix;

    if (!inst_wwdm_95_image(image, sizeof(image))) return 0;
    base = strrchr(image, '\\');
    if (base == NULL) return 0;
    prefix = (size_t)(base + 1 - image);
    if (prefix + strlen(clsExtraName) >= W95_PATH) return 0;
    memcpy(path, image, prefix);
    strcpy(path + prefix, clsExtraName);
    return 1;
}

#define W95_HID_SKIP "USB HID is skipped because WINWDM or its StaticVxD path is unavailable.\n"

#define W95_HID_FOREIGN "hidclass.sys: kept (%s). Its bytes do not match the " \
                        "package or install record. USB HID is skipped.\n"

#define W95_HID_LEGACY_SKIP "USB HID is skipped because the legacy hidclass.sys could not be removed.\n"
#define W95_HID_LEGACY_PLAN "  the legacy hidclass.sys in %s\\SYSTEM32\\DRIVERS " \
                            "will be removed where its bytes match the install record\n"

enum { HID_UNREAD = -1, HID_SKIP, HID_PUT, HID_KEEP, HID_REFRESH };

static int sum_recorded(const char *name);

/* The folder of path by its 8.3 name; 0 where it is not there. */
static int hid_folder(const char *path, char *out)
{
    char dir[W95_PATH];
    char *base;
    DWORD n;

    inst_copy(dir, path, sizeof(dir));
    base = strrchr(dir, '\\');
    if (base == NULL) return 0;
    base[base == dir + 2] = '\0';     /* a root keeps its backslash */
    n = GetShortPathNameA(dir, out, W95_PATH);
    return n != 0 && n < W95_PATH;
}

/* Two paths of the stand-in are one where their folders are, by a long or
 * an 8.3 name. The file itself need not be there. */
static int hid_same(const char *a, const char *b)
{
    char dirA[W95_PATH], dirB[W95_PATH];

    return inst_eq(a, b) || (hid_folder(a, dirA) && hid_folder(b, dirB) &&
                             inst_eq(dirA, dirB));
}

/* Usable bytes are not ownership: the receipt is left as it is. */
static int hid_kept(const char *path, const char *hash, const char *package,
                    int quiet)
{
    if (!inst_eq(hash, package) && !inst_eq(hash, rec.HidHash) &&
        !inst_eq(hash, rec.HidNextHash)) {
        if (!quiet) say(W95_HID_FOREIGN, path);
        return HID_SKIP;
    }
    if (!quiet) say("hidclass.sys: kept (%s).\n", path);
    return HID_KEEP;
}

static int hid_probe(char *path, char *package, int quiet)
{
    char hash[65];
    char legacy[W95_PATH];
    int state;

    if (!hid_target(path)) {
        if (!quiet) say(W95_HID_SKIP);
        return HID_SKIP;
    }
    if (!file_hash(clsExtraSrc, package, NULL)) {
        if (!quiet) say("%s could not be read: USB HID is skipped.\n", clsExtraSrc);
        return HID_UNREAD;
    }
    state = file_state(path);
    if (state == 0) return HID_PUT;
    if (state != 1 || !file_hash(path, hash, NULL)) {
        if (!quiet) say("%s could not be read: USB HID is skipped.\n", path);
        return HID_UNREAD;
    }
    /* WINWDM's folder can be SYSTEM32\DRIVERS itself. The SUM row then
     * proves this same file, and becomes its receipt. */
    sum_path(clsExtraName, legacy, sizeof(legacy));
    if (!rec.HidPath[0] && inst_w95_rec_ours_as(&rec, clsExtraName, hash) &&
        hid_same(path, legacy)) {
        inst_copy(rec.HidPath, path, sizeof(rec.HidPath));
        inst_copy(rec.HidHash, hash, sizeof(rec.HidHash));
    }
    if (!inst_eq(hash, package) &&
        ((inst_eq(hash, rec.HidHash) && hid_same(path, rec.HidPath)) ||
         (inst_eq(hash, rec.HidNextHash) && hid_same(path, rec.HidNextPath))))
        return HID_REFRESH;
    return hid_kept(path, hash, package, quiet);
}

static int prn_key(int *driver);

/* 1 the port monitor's file alone is left, beside a registration that is
 * another's: no work, it and its sum stay for the uninstall
 * (inst_prnmon_plan). A copy a stopped run left beside it is work, and so
 * is one that cannot be read: the removal says so. */
static int prn_left_alone(void)
{
    static const char *const temps[] = { ".RD~", ".RD$" };
    char path[W95_PATH];
    char hash[65];
    int driver;
    int i;

    if (prn_key(&driver) != 1 || driver != 0) {
        return 0;
    }
    sum_path("rdcuprmn.dll", path, sizeof(path));
    for (i = 0; i < 2; i++) {
        strcpy(strrchr(path, '.'), temps[i]);
        if (file_state(path) != 0 && (!file_hash(path, hash, NULL) ||
            inst_w95_rec_ours_as(&rec, "rdcuprmn.dll", hash))) {
            return 0;
        }
    }
    return 1;
}

/* 1 the record still names a file of the set, or the printer monitor. */
static int set_recorded(int set)
{
    int i;

    for (i = 0; i < 5 && setFiles[set][i] != NULL; i++) {
        if (sum_recorded(setFiles[set][i]) &&
            (_stricmp(setFiles[set][i], "rdcuprmn.dll") != 0 ||
             !prn_left_alone())) {
            return 1;
        }
    }
    return set == INST_SET_PRN && rec.Printer;
}

/* 1 what is left of the printer set is the port monitor's file: its devices
 * went in an earlier run, and one that is there now is not this package's. */
static int prn_monitor_left(void)
{
    int i;

    for (i = 0; i < 5 && setFiles[INST_SET_PRN][i] != NULL; i++) {
        if (_stricmp(setFiles[INST_SET_PRN][i], "rdcuprmn.dll") != 0 &&
            sum_recorded(setFiles[INST_SET_PRN][i])) {
            return 0;
        }
    }
    return !rec.Printer;
}

/* The boxes as the page, the switches and the record have them, in that
 * order; ticked where none says anything. */
static void sets_choose(int recorded)
{
    int s;

    for (s = 0; s < INST_SETS; s++) {
        int v = setPick[s] >= 0 ? setPick[s] : inst_set_switch(ops->Opts, s);

        setOn[s] = v >= 0 ? v : !(recorded &&
                   inst_w95_rec_has_set(&rec, inst_set_off_name(s)));
    }
}

/* A set to take away, or its choice changed since the record: work for this
 * run where this package is installed. rec holds the record. */
static int sets_owed(void)
{
    int ours = 0;
    int s;
    int i;

    if (!rec.Whole) {
        return 0;
    }
    for (i = 0; i < nCtl; i++) {
        ours |= ctls[i].Ctrl.Owner == STK_O_OURS;
    }
    for (s = 0; s < INST_SETS; s++) {
        int off = inst_w95_rec_has_set(&rec, inst_set_off_name(s));

        if (set_there(s) && (setOn[s] ? ours && off :
                             (ours && !off) || set_recorded(s))) {
            return 1;
        }
    }
    return 0;
}

/* USB HID left out, left partial or left to repair by an earlier run is
 * work for this one, as serial_owed's set is. A stand-in this run could not
 * use is not. */
static int hid_owed(void)
{
    char path[W95_PATH], package[65];
    int decision;
    int i;

    for (i = 0; i < nCtl && ctls[i].Ctrl.Owner != STK_O_OURS; i++) {
    }
    if (i == nCtl || !clsInfThere[0] || !clsHid) return 0;
    if (rec.HidNextPath[0]) return 1;
    decision = hid_probe(path, package, 1);
    if (decision <= HID_SKIP) return 0;
    if (decision != HID_KEEP || sum_recorded(clsExtraName)) return 1;
    join(path, sizeof(path), winDir, "INF\\OTHER");
    join(path, sizeof(path), path, clsInfName[0]);
    if (class_file_owed(clsInfSrc[0], path)) return 1;
    sum_path(clsImgName[0], path, sizeof(path));
    return class_file_owed(clsImgSrc[0], path);
}

static int record_write(void);
static int net_removal_ready(int optOut);

static int net_pfw_refuse(void)
{
    reject("/nordcupfw cannot be used while Windows 95 Thunderbolt networking "
           "is enabled. Use /notbnet to turn networking off.\n");
    return INST_EXIT_REFUSED;
}

static int net_pfw_required(int needMailbox)
{
    if (ops->Opts->NoPfw &&
        (needMailbox || !net_removal_ready(nativeNet.Write && !nativeNet.Value))) {
        net_pfw_refuse();
        return 0;
    }
    if (needMailbox && !pfwPresent) {
        reject("Windows 95 Thunderbolt networking requires RDCUPFW.VXD from this package.\n");
        return 0;
    }
    return 1;
}

static int pfw_mode95(int needMailbox)
{
    return inst_pfw_mode(INST_PFW_SYS_9X, 0, pfwPresent, cmInclude || needMailbox,
                         !ops->Opts->NoPfw);
}

/* The mode the run acts by (inst_pfw_usb_mode; design record 0290): a USB
 * controller this run installs, or one this project's driver has. The
 * plan's box stays the Thunderbolt support's. */
static int pfw_run_mode95(void)
{
    int usbIn = 0;
    int i;

    for (i = 0; i < nCtl; i++) {
        usbIn |= ctls[i].Ctrl.Type != W95_T_CM &&
                 (ctls[i].Install || ctls[i].Ctrl.Owner == STK_O_OURS);
    }
    return inst_pfw_usb_mode(pfwMode, INST_PFW_SYS_9X, pfwPresent,
                             ops->Opts->NoPfw, usbIn);
}

/* 1 when that VxD is to run its decode pass alone. */
static int pfw_decode_only95(void)
{
    char path[W95_PATH];
    int tb;
    int i;

    /* Its image is there while its controller is not. */
    join(path, sizeof(path), winDir, "SYSTEM32\\DRIVERS\\rdcucm.sys");
    tb = file_state(path) != 0;
    for (i = 0; i < nCtl; i++) {
        tb |= ctls[i].Ctrl.Type == W95_T_CM &&
              (ctls[i].Install || ctls[i].Ctrl.Owner == STK_O_OURS);
    }
    return inst_pfw_decode_only(pfwMode, pfw_run_mode95(), tb);
}

/* A run with nothing to install, remove or record: it ends with nothing
 * changed, RDCUPFW.VXD too. */
static int nothing_to_do(void)
{
    return planned == 0 && !audioSelected && !gbAny &&
           !retired_net_recorded() && !nativeNet.Value && !nativeNet.Write &&
           !cm_stage_only() && !serial_owed() && !hid_owed() && !sets_owed() &&
           pfwMode != INST_VSD_SELECTED && pfwMode != INST_VSD_DESELECTED &&
           !ops->Opts->NoTbNet;
}

static void pfw_plan(void)
{
    if (pfwMode == INST_VSD_SELECTED) {
        say("  [x] Find controllers and devices above 4 GB (RDCUPFW.VXD)\n");
    } else if (pfwMode == INST_VSD_DESELECTED) {
        say("  [ ] Find controllers and devices above 4 GB (RDCUPFW.VXD)\n");
    } else if (!ops->Opts->List || nothing_to_do()) {
        return;
    } else if (pfw_run_mode95() == INST_VSD_SELECTED) {
        say("(/list) RDCUPFW.VXD would be installed with the USB drivers: at "
            "each start it\nkeeps the address the BIOS gave a USB "
            "controller.\n");
    } else if (pfw_run_mode95() == INST_VSD_DESELECTED) {
        say("(/list) RDCUPFW.VXD would not be installed (/nordcupfw). Setup's "
            "own copy, if\nthere, would be removed.\n");
    }
}

static void no_work(void)
{
    if (ops->Window) {
        say(W95_NO_WORK "\n");
        return;
    }
    say("No controller is to be installed: nothing is changed. (The "
        "controller switches\n/uhci, /ohci, /ehci and /xhci tick a "
        "box.)\n");
}

static int page_has_box(void)
{
    int offered[W95_CHOICES];
    int on[W95_CHOICES];

    inst_w95_boxes(offered, on);
    return offered[W95_C_OLD] || offered[W95_C_XHCI] || offered[W95_C_TB] ||
           offered[W95_C_AUDIO];
}

int inst_w95_plan_out(void)
{
    const INST_OPTS *o = ops->Opts;
    const char *refusal;
    char label[128];
    int t;
    int i;

    if (o->Uninstall) {
        return ops->Window ? uninstall_plan(0) : -1;
    }
    planned = inst_w95_plan(ctls, nCtl, o->StkTick, o->StkUntick, box,
                            first, &refusal);
    (void)inst_w95_cm_plan(ctls, nCtl, 0, &cmBox);
    cmInclude = inst_tb_box_default(cmThere, cmBox.Count != 0,
                                    o->Thunderbolt || o->TbNet,
                                    cmBox.Other != 0, cmBox.Ours != 0);
    if (cmPick >= 0) {
        cmInclude = cmThere && cmPick;
    }
    planned += inst_w95_cm_plan(ctls, nCtl, cmInclude, &cmBox);
    /* The give-back (design record 0061, section 6.1; questions 1467, 1469,
     * 1471 and 1477): asked by an untick switch alone; a controller not
     * read of an asked type stops the run; a run that would give back every
     * controller of this project's and install none is the uninstall. */
    {
        int asked[STK_TYPES];
        int stays = planned > 0;
        inst_w95_gb_asked(o->StkUntick, asked);
        gbAny = 0;
        for (i = 0; i < nCtl; i++) {
            gbAct[i] = inst_w95_gb(&ctls[i], asked);
            if (gbAct[i] == W95_GB_STOP && refusal == NULL) {
                refusal = "a controller of a type to be given back could not "
                          "be read.";
            }
            if (gbAct[i] == W95_GB_REMOVE) {
                gbAny = 1;
            } else if (ctls[i].Ctrl.Owner == STK_O_OURS &&
                       ctls[i].Ctrl.State != STK_S_ABSENT) {
                stays = 1;
            }
            note("w95: %s: give-back %d\n", ctls[i].Id, gbAct[i]);
        }
        gbInf[0] = inst_w95_gb_inf_goes(ctls, nCtl, gbAct, STK_T_XHCI);
        gbInf[1] = inst_w95_gb_inf_goes(ctls, nCtl, gbAct, STK_T_EHCI);
        if (gbAny && !stays && refusal == NULL) {
            refusal = "with these switches every controller of this "
                      "project's would be given back and none installed: "
                      "that is the uninstall (/uninstall).";
        }
        /* A give-back an earlier run left pending (its record's PEND
         * lines): taken up where no controller of its INF's types is this
         * project's, installed in this run, or not read. The record read
         * here renames nothing; the run reads it again. */
        i = record_read(0) > 0;
        sets_choose(i);
        if (i) {
            for (i = 0; i < 2; i++) {
                if (rec.Pending[i] && !gbInf[i] &&
                    inst_w95_gb_inf_resume(ctls, nCtl, i == 0 ? STK_T_XHCI :
                                                       STK_T_EHCI)) {
                    gbInf[i] = 1;
                    gbAny = 1;
                    note("w95: %s: a give-back left pending is taken up\n",
                         infName[i]);
                }
            }
        }
    }
    say("USB host controllers (Windows 95, under rdc-winwdm):\n");
    for (t = 0; t < STK_TYPES; t++) {
        if (box[t].State == STK_B_NONE) {
            continue;
        }
        inst_stk_console_label(&box[t], label, sizeof(label));
        say("  [%c] %s\n", first[t] ? 'x' : ' ', label);
    }
    if (nCtl == 0) {
        say("  none found\n");
    }
    if (box[STK_T_UHCI].State != STK_B_NONE ||
        box[STK_T_OHCI].State != STK_B_NONE ||
        box[STK_T_EHCI].State != STK_B_NONE) {
        /* Question 1435: say that the three boxes act as one. */
        inst_stk_boxes_one_note(label, sizeof(label));
        say("  %s\n", label);
    }
    for (i = 0; i < nCtl; i++) {
        say("  %-30.30s %s\n", ctls[i].Desc[0] ? ctls[i].Desc : ctls[i].Id,
            gbAct[i] == W95_GB_REMOVE ? W95_GB_ROW :
            inst_w95_row(&ctls[i], first));
        note("w95: %s: install %d\n", ctls[i].Id, ctls[i].Install);
    }
    if (cmThere) {
        say("  [%c] Thunderbolt / USB4\n", cmInclude ? 'x' : ' ');
    }
    switch (usbdHow) {
    case W95_USBD_COPY:
        say("usbd.sys: placed in %s\n", usbdPath[0]);
        break;
    case W95_USBD_REPLACE:
        say("usbd.sys: an older build of this project's, replaced (%s)\n",
            usbdPath[usbdWhere]);
        break;
    case W95_USBD_KEEP:
        say("usbd.sys: this project's, kept (%s)\n", usbdPath[usbdWhere]);
        break;
    default:
        say("usbd.sys: the system has one (%s); left as it is\n",
            usbdPath[usbdWhere]);
        break;
    }
    for (i = 0; i < W95_INFS; i++) {
        if ((i == 0 && w95_skip_xhci_inf() && !gbInf[0]) ||
            (i == 2 && !cmInclude)) {
            continue;
        }
        if (i < 2 && gbInf[i]) {
            say("The INF %s and %s: taken away (their controllers given "
                "back)\n", infName[i], imgName[i]);
        } else {
            say("The INF %s: put in %s\\INF\\OTHER\n", infName[i], winDir);
        }
    }
    for (i = 0; i < (int)(sizeof(clsInfName) / sizeof(clsInfName[0])); i++) {
        if (cls_in(i)) {
            if (i == 0) {
                char path[W95_PATH];
                char package[65];
                int decision;

                decision = hid_probe(path, package, 0);
                if (decision <= HID_SKIP) continue;
                if (sum_recorded(clsExtraName)) say(W95_HID_LEGACY_PLAN, winDir);
                if (decision == HID_PUT) say("hidclass.sys: put in %s.\n", path);
                if (decision == HID_REFRESH) say("hidclass.sys: refresh in %s.\n", path);
            }
            say("The class driver %s and %s: put in %s\\INF\\OTHER and "
                "%s\\SYSTEM32\\DRIVERS\n", clsInfName[i], clsImgName[i],
                winDir, winDir);
        }
    }
    if (cls_in(1)) {
        say("%s: put in %s\\SYSTEM\n", serialPortName, winDir);
    }
    if (cls_in(2)) {
        say("rdcuprmn.dll: put in %s\\SYSTEM and register USB Printer Port (RDC)\n", winDir);
    }
    if (set_in(INST_SET_STOR)) {
        say("The storage set %s and %s: put in %s\\INF\\OTHER; %s in "
            "%s\\SYSTEM32\\DRIVERS; %s in %s\\SYSTEM\\IOSUBSYS\n",
            mscInfName[0], mscInfName[1], winDir, mscImgName, winDir,
            mscPdrName, winDir);
    }
    for (i = 0; i < INST_SETS; i++) {
        if (!set_there(i)) {
            continue;
        }
        say("  [%c] %s (%s)\n", setOn[i] ? 'x' : ' ', inst_set_label(i),
            inst_set_switches(i));
        if (!setOn[i] && set_recorded(i)) {
            say("      %s\n", inst_set_away(i));
        }
    }
    if (audioAvailable) {
        say("  [%c] Class: USB audio and MIDI (/audio or /noaudio)\n",
            audioSelected ? 'x' : ' ');
        say("  USB audio and MIDI use rdc-winwdm's Windows 95 WinMM driver.\n"
            "  See the kit's hosted WinMM instructions for availability.\n"
            "  The kit has HOSTCTL.EXE in 95\\ in 1.4 and HOST\\ in earlier kits.\n");
        if (audioSelected) {
            say("  %s and %s: put in %s\\SYSTEM32\\DRIVERS\n"
                "  %s and %s: put in %s\\INF\\OTHER\n",
                audioName[0], audioName[1], winDir, audioName[2], audioName[3],
                winDir);
        }
    }
    say("\n");
    if (refusal != NULL) {
        reject("Cannot continue: %s\n", refusal);
        return INST_EXIT_REFUSED;
    }
    if (!net_cm_required()) {
        return INST_EXIT_REFUSED;
    }
    pfwMailbox = net_plan95(-1, &nativeNet);
    pfwMode = pfw_mode95(pfwMailbox);
    if ((o->TbNet || o->List || o->Yes || ops->Window) &&
        !net_pfw_required(pfwMailbox)) {
        return INST_EXIT_REFUSED;
    }
    if ((o->List || o->Yes || o->Thunderbolt || givenOpts != NULL) && o->Pfw &&
        pfwMode != INST_VSD_SELECTED) {
        reject("RDCUPFW is part of the Thunderbolt / USB4 support.\n");
        return INST_EXIT_REFUSED;
    }
    pfw_plan();
    if (nativeNet.Enabled) {
        say("  [%c] Thunderbolt networking (/tbnet or /notbnet)\n",
            nativeNet.Value ? 'x' : ' ');
    }
    if (o->List) {
        say("(/list: nothing will be changed.)\n");
        return INST_EXIT_DONE;
    }
    /* The window's first plan goes on where its page has a box to tick. */
    if (planned == 0 && !audioSelected && !(ops->Window && page_has_box()) &&
        !(audioAvailable && !o->Yes && !o->NoAudio) &&
        !gbAny && !retired_net_recorded() && !nativeNet.Value &&
        !nativeNet.Write && !cm_stage_only() && !(cmThere && cmBox.Count) &&
        !serial_owed() && !hid_owed() && !sets_owed() &&
        pfwMode == INST_VSD_INACTIVE && !o->Pfw && !o->NoTbNet) {
        no_work();
        return INST_EXIT_DONE;
    }
    return -1;
}

void inst_w95_plan_choices(int *tb, int *audio, int *net)
{
    *tb = cmInclude;
    *audio = audioSelected;
    *net = nativeNet.Value != 0;
}

void inst_w95_boxes(int offered[W95_CHOICES], int on[W95_CHOICES])
{
    int t;

    offered[W95_C_OLD] = 0;
    on[W95_C_OLD] = 0;
    for (t = 0; t < STK_TYPES; t++) {
        if (t != STK_T_XHCI && box[t].State != STK_B_NONE) {
            offered[W95_C_OLD] = 1;
            on[W95_C_OLD] |= first[t] != 0;
        }
    }
    offered[W95_C_XHCI] = box[STK_T_XHCI].State != STK_B_NONE;
    on[W95_C_XHCI] = first[STK_T_XHCI] != 0;
    offered[W95_C_TB] = cmThere != 0;
    on[W95_C_TB] = cmInclude != 0;
    offered[W95_C_AUDIO] = audioAvailable != 0;
    on[W95_C_AUDIO] = audioSelected != 0;
    for (t = 0; t < INST_SETS; t++) {
        offered[W95_C_SETS + t] = set_there(t) != 0;
        on[W95_C_SETS + t] = set_in(t) != 0;
    }
}

int inst_w95_choose(const int on[W95_CHOICES])
{
    int offered[W95_CHOICES];
    int now[W95_CHOICES];
    int changed[W95_CHOICES];
    int t;
    int i;

    if (!ops->Window || ops->Opts->Uninstall) {
        return INST_EXIT_REFUSED;
    }
    inst_w95_boxes(offered, now);
    if (givenOpts == NULL) {
        givenOpts = ops->Opts;
        memcpy(firstOn, now, sizeof(firstOn));
        pageOps = *ops;
        pageOps.Opts = &pageOpts;
        ops = &pageOps;
    }
    for (i = 0; i < W95_CHOICES; i++) {
        changed[i] = offered[i] && (on[i] != 0) != firstOn[i];
    }
    pageOpts = *givenOpts;
    for (t = 0; t < STK_TYPES; t++) {
        i = t == STK_T_XHCI ? W95_C_XHCI : W95_C_OLD;
        if (changed[i]) {
            pageOpts.StkTick[t] = on[i] != 0;
            pageOpts.StkUntick[t] = on[i] == 0;
        }
    }
    cmPick = -1;
    if (changed[W95_C_TB]) {
        cmPick = on[W95_C_TB] != 0;
        pageOpts.Thunderbolt = cmPick;
        if (!cmPick) {
            pageOpts.TbNet = 0;
        }
    }
    audioSelected = firstOn[W95_C_AUDIO];
    if (changed[W95_C_AUDIO]) {
        audioSelected = on[W95_C_AUDIO] != 0;
        pageOpts.Audio = audioSelected;
        pageOpts.NoAudio = !audioSelected;
    }
    for (t = 0; t < INST_SETS; t++) {
        setPick[t] = changed[W95_C_SETS + t] ? on[W95_C_SETS + t] != 0 : -1;
    }
    i = inst_w95_plan_out();
    if (i < 0 && nothing_to_do()) {
        no_work();
        return INST_EXIT_DONE;
    }
    return i;
}

static int audio_ask(void)
{
    char text[1024];
    char line[16];
    int answer;
    const INST_OPTS *o = ops->Opts;

    if (audioAvailable && !o->Yes && !o->Audio && !o->NoAudio) {
        inst_yesno_question(text, sizeof(text), "Install USB audio and MIDI?",
                            "install it", "leave it out", 0);
        do {
            if (!ops->Ask(INST_Q_NTAUDIO, text, line, sizeof(line))) {
                return 0;
            }
            answer = inst_tb_answer(line, 0);
        } while (answer < 0);
        audioSelected = answer;
    }
    return 1;
}

/* -2 unreadable or invalid, -1 absent (the CM defaults to off).
 * Group out-of-range DWORDs as 3. The driver defaults them to off, but
 * each per-CM value must be zero or absent before removing the VxD. */
static int net_value(HKEY k)
{
    DWORD type = 0;
    DWORD value = 0;
    DWORD n = sizeof(value);
    LONG e = RegQueryValueExA(k, RETIRED_NET_VALUE, NULL, &type,
                              (BYTE *)&value, &n);

    if (absent(e)) {
        return -1;
    }
    if (e != ERROR_SUCCESS || (type != REG_DWORD && type != REG_BINARY) ||
        n != sizeof(value)) {
        return -2;
    }
    return value > 2 ? 3 : (int)value;
}

static int net_machine_mode(void)
{
    HKEY key;
    int mode;
    LONG e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, INST_MW_KEY, 0, KEY_QUERY_VALUE, &key);

    if (e != ERROR_SUCCESS) {
        return absent(e) ? -1 : -2;
    }
    mode = net_value(key);
    RegCloseKey(key);
    return mode == 3 ? 0 : mode;
}

static int net_write_mode(HKEY key, DWORD mode)
{
    if (RegSetValueExA(key, RETIRED_NET_VALUE, 0, REG_DWORD,
                       (const BYTE *)&mode, sizeof(mode)) != ERROR_SUCCESS ||
        !w95_read_back(key, RETIRED_NET_VALUE, REG_DWORD, &mode, sizeof(mode))) {
        return 0;
    }
    ops->Changed();
    return 1;
}

typedef enum _W95_NET_OP {
    W95_NET_READ,
    W95_NET_OPT_OUT,
    W95_NET_RETIRE
} W95_NET_OP;

static int net_binding(HKEY node, W95_NET_OP op, int *mode, int *changed)
{
    char driver[INST_DRIVER_BYTES];
    char path[INST_DRIVER_PATH_CHARS];
    char image[W95_PATH];
    HKEY key;
    LONG e;
    int r = w95_reg_text(node, "Driver", driver, sizeof(driver));
    int value;

    if (r <= 0 || !driver[0]) {
        return r >= 0;
    }
    if (!inst_driver_key_path(path, sizeof(path), 0, driver) ||
        RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &key) !=
            ERROR_SUCCESS) {
        return 0;
    }
    r = w95_reg_text(key, "NTMPDriver", image, sizeof(image));
    if (r <= 0 || (!inst_eq(image, "rdcucm.sys") && !inst_eq(image, "rdcucm"))) {
        RegCloseKey(key);
        return r >= 0;
    }
    value = net_value(key);
    RegCloseKey(key);
    if (value == -2) {
        return 0;
    }
    /* Prefer native mode, then hosted mode, for the networking plan. */
    if (value == 2 || (*mode < 1 && value > *mode) || (value == 1 && *mode == 3)) {
        *mode = value;
    }
    /* Mode 2 belongs to the native client. Only an opt-out may clear it. */
    if ((op == W95_NET_OPT_OUT && value > 0) ||
        (op == W95_NET_RETIRE && value >= 0 && value < 2)) {
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_SET_VALUE | KEY_QUERY_VALUE,
                          &key) != ERROR_SUCCESS) {
            return 0;
        }
        if (op == W95_NET_OPT_OUT) {
            r = net_write_mode(key, 0);
        } else {
            e = RegDeleteValueA(key, RETIRED_NET_VALUE);
            if (e == ERROR_SUCCESS) {
                ops->Changed();
                *changed = 1;
            }
            r = e == ERROR_SUCCESS || absent(e);
        }
        RegCloseKey(key);
        return r;
    }
    return 1;
}

/* Enum\\enumerator\\device\\instance includes bindings for absent hardware.
 * The bound image identifies the CM independently of this package's INF. */
static int net_enum_bindings(HKEY parent, int depth, W95_NET_OP op,
                             int *mode, int *changed)
{
    DWORD i;
    int ok = 1;

    for (i = 0;; i++) {
        char name[INST_ID_CHARS];
        DWORD n = sizeof(name);
        HKEY key;
        LONG e = RegEnumKeyExA(parent, i, name, &n, NULL, NULL, NULL, NULL);

        if (e == ERROR_NO_MORE_ITEMS) {
            return ok;
        }
        if (e != ERROR_SUCCESS) {
            return 0;
        }
        /* Network holds protocol instances. A failed protocol removal can
         * leave a Driver link there after its NetTrans key is gone. */
        if (depth == 2 && inst_eq(name, "Network")) {
            continue;
        }
        if (RegOpenKeyExA(parent, name, 0, KEY_READ, &key) != ERROR_SUCCESS) {
            ok = 0;
            continue;
        }
        if (depth ? !net_enum_bindings(key, depth - 1, op, mode, changed)
                  : !net_binding(key, op, mode, changed)) {
            ok = 0;
        }
        RegCloseKey(key);
    }
}

static int net_driver_modes(int *mode, W95_NET_OP op, int *changed)
{
    HKEY root;
    int ok;

    *mode = -1;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Enum", 0, KEY_READ, &root) !=
        ERROR_SUCCESS) {
        return 0;
    }
    ok = net_enum_bindings(root, 2, op, mode, changed);
    RegCloseKey(root);
    return ok;
}

static int net_removal_ready(int optOut)
{
    int mw = net_machine_mode();
    int mode;

    return mw != -2 && net_driver_modes(&mode, W95_NET_READ, NULL) &&
           (optOut || (mw != 2 && mode <= 0));
}

/* A plan without network media can still leave an existing native setting. */
static int net_plan95(int answer, INST_TBNET *plan)
{
    const INST_OPTS *o = ops->Opts;
    int mw = net_machine_mode();
    int current = mw;
    int sw = o->TbNet ? 1 : o->NoTbNet ? 0 : -1;

    if (mw == -1) {
        /* Keep the settings found for the UI. The removal gate also
         * requires the scan to have completed successfully. */
        (void)net_driver_modes(&current, W95_NET_READ, NULL);
    }
    inst_tbnet_decide(INST_TBNET_WIRED,
                      o->NoTbNet || (net_cm_available() && netThere),
                      sw, current == 1 || current == 2, answer, 0, 1, plan);
    if (plan->Value) {
        plan->Value = 2;
        if (mw != 2) {
            plan->Write = 1;  /* Keep native-client mode when Setup rewrites the CM key. */
        }
    }
    return plan->Enabled ? plan->Value != 0 : current == 2;
}

int inst_w95_ask(void)
{
    if (ops->Opts->Uninstall) {
        return -1;
    }
    {
        int ask;
        int def;
        int answer;
        char text[1024];
        char line[16];
        const INST_OPTS *o = ops->Opts;

        cmInclude = inst_tb_decide(cmThere, cmBox.Count != 0, o->Yes,
            o->Thunderbolt || o->TbNet, 0, cmBox.Other != 0, 0, cmBox.Ours != 0,
            &ask, &def);
        if (ask) {
            inst_yesno_question(text, sizeof(text),
                "Install Thunderbolt / USB4 support?", "install it",
                cmBox.Ours ? "do not install it (the installed driver is kept)"
                           : "do not install it", def);
            do {
                if (!ops->Ask(INST_Q_TB, text, line, sizeof(line))) {
                    return INST_EXIT_REFUSED;
                }
                answer = inst_tb_answer(line, def);
            } while (answer < 0);
            cmInclude = answer;
        }
        (void)inst_w95_cm_plan(ctls, nCtl, cmInclude, &cmBox);
    }
    if (!net_cm_required()) {
        return INST_EXIT_REFUSED;
    }
    pfwMailbox = net_plan95(-1, &nativeNet);
    if (nativeNet.Enabled && !ops->Opts->TbNet &&
        !ops->Opts->NoTbNet && !ops->Opts->Yes && !ops->Opts->List) {
        char question[256];
        char line[16];
        int answer;

        inst_yesno_question(question, sizeof(question), "Install Thunderbolt networking?",
                            "turn it on", "leave it off", nativeNet.First);
        do {
            if (!ops->Ask(INST_Q_TBNET, question, line, sizeof(line))) {
                return INST_EXIT_REFUSED;
            }
            answer = inst_tb_answer(line, nativeNet.First);
        } while (answer < 0);
        pfwMailbox = net_plan95(answer, &nativeNet);
    }
    if (!net_pfw_required(pfwMailbox)) {
        return INST_EXIT_REFUSED;
    }
    if (ops->Opts->Pfw && pfw_mode95(pfwMailbox) != INST_VSD_SELECTED) {
        say("RDCUPFW is part of the Thunderbolt / USB4 support.\n");
        return INST_EXIT_REFUSED;
    }
    {
        int mode = pfw_mode95(pfwMailbox);

        if (pfwMode != mode) {
            pfwMode = mode;
            pfw_plan();
        }
    }
    planned = 0;
    {
        int i;
        for (i = 0; i < nCtl; i++) {
            planned += ctls[i].Install;
        }
    }
    if (!audio_ask()) return INST_EXIT_REFUSED;
    if (nothing_to_do()) {
        if (audioAvailable && !ops->Opts->Yes && !ops->Opts->NoAudio) {
            no_work();
        }
        return INST_EXIT_DONE;
    }
    return ops->Confirm("Install the drivers as listed") ? -1 :
           INST_EXIT_REFUSED;
}

/* ---- the run ------------------------------------------------------------------------- */

/* from copied to a temporary name beside to, then renamed into place
 * (design record 0024, section 9: a stop midway leaves none or a whole
 * one). 1 done. */
static int put_file_checked(const char *from, const char *to, const char *expected)
{
    char tmp[W95_PATH];
    char bak[W95_PATH];
    char hash[65];
    char *dot;
    int had;
    int bakState;
    int toState;

    inst_copy(tmp, to, sizeof(tmp));
    dot = strrchr(tmp, '.');
    if (dot == NULL || strchr(dot, '\\') != NULL) {
        return 0;
    }
    strcpy(dot, ".RD$");
    inst_copy(bak, tmp, sizeof(bak));
    bak[strlen(bak) - 1] = '~';
    /* An earlier file is renamed aside, not deleted, so that a rename that
     * fails leaves it in place. A file left aside by a run that could not
     * put it back is put back first; where that fails too, both recovery
     * files are left as they are. */
    bakState = file_state(bak);
    toState = file_state(to);
    if (bakState < 0 || toState < 0) {
        return 0;
    }
    if (bakState == 1) {
        if (toState == 0) {
            if (!MoveFileA(bak, to)) {
                return 0;
            }
        } else {
            DeleteFileA(bak);
        }
    }
    SetFileAttributesA(tmp, FILE_ATTRIBUTE_NORMAL);   /* read-only from a CD */
    DeleteFileA(tmp);
    if (!inst_jrnw_copy(from, tmp, 0, 0)) {
        DWORD error = GetLastError();

        if (expected != NULL) DeleteFileA(tmp);
        SetLastError(error);
        return 0;
    }
    /* The record owns the expected bytes. Verify them before renaming
     * the temporary file over an installed image or publishing an INF. */
    if (expected != NULL &&
        (!file_hash(tmp, hash, NULL) || _stricmp(hash, expected) != 0)) {
        DeleteFileA(tmp);
        return 0;
    }
    had = toState == 1 || (toState == 0 && bakState == 1);
    SetFileAttributesA(to, FILE_ATTRIBUTE_NORMAL);
    if (had && !MoveFileA(to, bak)) {
        DeleteFileA(tmp);
        return 0;
    }
    if (!MoveFileA(tmp, to)) {
        if (!had || MoveFileA(bak, to)) {
            DeleteFileA(tmp);
        }
        return 0;
    }
    if (had) {
        DeleteFileA(bak);
    }
    return 1;
}

static int put_file(const char *from, const char *to)
{
    return put_file_checked(from, to, NULL);
}

/* One package INF's copy into INF\OTHER (design record 0071, section 8):
 * put in place and recorded for the update's cleanup - its name, the
 * package's hash of it and whether it was put and read back as those
 * bytes - so the cleanup deletes its older copies only where its
 * replacement is in place. 1 put and read back as the package's bytes; 0
 * not (the caller reports the failure). */
static int put_inf_expected(const char *name, const char *src, const char *to,
                            const char *expected)
{
    char srcHash[65];
    char toHash[65];
    int ok = 0;

    if (nInfNew >= (int)(sizeof(infNew) / sizeof(infNew[0]))) {
        return 0;
    }
    inst_copy(infNew[nInfNew].name, name, sizeof(infNew[nInfNew].name));
    infNew[nInfNew].hash[0] = '\0';
    if (expected != NULL || file_hash(src, srcHash, NULL)) {
        const char *hash = expected != NULL ? expected : srcHash;

        inst_copy(infNew[nInfNew].hash, hash, sizeof(infNew[nInfNew].hash));
        if (put_file_checked(src, to, expected) &&
            file_hash(to, toHash, NULL) && _stricmp(toHash, hash) == 0) {
            ok = 1;
        }
    }
    infNew[nInfNew].ok = ok;
    nInfNew++;
    return ok;
}

static int put_inf_new(const char *name, const char *src, const char *to)
{
    return put_inf_expected(name, src, to, NULL);
}

/* The record's three names in the Windows folder: RDCUW95.REC, its new
 * text while it is written (RDCUW95.RE$), and the earlier record while
 * the new one takes its place (RDCUW95.RE~). */
static void record_paths(char *recPath, char *tmp, char *bak)
{
    join(recPath, W95_PATH, winDir, W95_REC_NAME);
    inst_copy(tmp, recPath, W95_PATH);
    strcpy(tmp + strlen(tmp) - 3, "RE$");
    inst_copy(bak, recPath, W95_PATH);
    strcpy(bak + strlen(bak) - 3, "RE~");
}

/* The record written whole under RDCUW95.RE$; the earlier record renamed
 * RDCUW95.RE~, the new one renamed into place, the earlier one deleted.
 * Windows 95 has no MoveFileEx, so a stop between the renames leaves the
 * new text or the earlier one under a name record_read takes up. 1
 * written; 0 not, the earlier record put back under its name. */
static int record_write(void)
{
    char path[W95_PATH];
    char tmp[W95_PATH];
    char bak[W95_PATH];
    char *text;
    HANDLE h;
    DWORD wrote = 0;
    int ok;
    int had;

    text = (char *)malloc(W95_REC_BYTES);
    if (text == NULL || !inst_w95_rec_text(&rec, text, W95_REC_BYTES)) {
        free(text);
        note("w95: record NOT written: it does not fit its form\n");
        return 0;
    }
    record_paths(path, tmp, bak);
    h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    ok = h != INVALID_HANDLE_VALUE &&
         WriteFile(h, text, (DWORD)strlen(text), &wrote, NULL) &&
         wrote == (DWORD)strlen(text);
    if (h != INVALID_HANDLE_VALUE && !CloseHandle(h)) {
        ok = 0;
    }
    had = file_state(path) == 1;
    if (ok && had) {
        SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
        DeleteFileA(bak);
        ok = MoveFileA(path, bak) != 0;
    }
    if (ok && !MoveFileA(tmp, path)) {
        ok = 0;
        if (had) {
            MoveFileA(bak, path);
        }
    }
    if (ok) {
        DeleteFileA(bak);
    } else {
        DeleteFileA(tmp);
    }
    note("w95: record %s %s:\n%s", path, ok ? "written" : "NOT written",
         text);
    free(text);
    return ok;
}

/* The bytes record_read_at last parsed (record 0250's take-up). */
static unsigned char recBytes[W95_REC_BYTES];
static DWORD recBytesLen;

/* One name's record read into rec: 1 read whole, 0 not there, -1 there
 * and not of its form. */
static int record_read_at(const char *path)
{
    DWORD n;
    unsigned char *b;
    int s = file_state(path);

    memset(&rec, 0, sizeof(rec));
    if (s == 0) {
        return 0;
    }
    b = s > 0 ? file_bytes(path, &n) : NULL;
    if (b == NULL || n >= W95_REC_BYTES ||
        !inst_w95_rec_parse((const char *)b, &rec)) {
        free(b);
        memset(&rec, 0, sizeof(rec));
        return -1;
    }
    memcpy(recBytes, b, n);
    recBytesLen = n;
    free(b);
    return 1;
}

/* The record an earlier install wrote, read into rec: 1 read, 0 none, -1
 * there and not of its form. Where RDCUW95.REC is not there, a stop in
 * record_write left the new text (RDCUW95.RE$, taken only whole, with its
 * END line) or the earlier record (RDCUW95.RE~): that one is put back
 * under the record's name and read; one there and not of its form is -1.
 * With take 0 (/list, which holds no guard and changes nothing) the one
 * found is read where it is and nothing is renamed or deleted. */
static int recFrom;                  /* record_read(0): 0 REC, 1 RE$, 2 RE~ */
static unsigned char recFromBytes[W95_REC_BYTES];   /* its bytes as parsed */
static DWORD recFromLen;

static int record_read(int take)
{
    char path[W95_PATH];
    char tmp[W95_PATH];
    char bak[W95_PATH];
    int r;

    record_paths(path, tmp, bak);
    recFrom = 0;
    r = record_read_at(path);
    if (r != 0) {
        return r;
    }
    if (record_read_at(tmp) > 0) {
        if (!take) {
            recFrom = 1;
            memcpy(recFromBytes, recBytes, recBytesLen);
            recFromLen = recBytesLen;
            return 1;
        }
        if (MoveFileA(tmp, path)) {
            note("w95: record taken up from %s\n", tmp);
            DeleteFileA(bak);
            return record_read_at(path);
        }
    }
    if (record_read_at(bak) > 0) {
        if (!take) {
            recFrom = 2;
            memcpy(recFromBytes, recBytes, recBytesLen);
            recFromLen = recBytesLen;
            return 1;
        }
        if (MoveFileA(bak, path)) {
            note("w95: record taken up from %s\n", bak);
            return record_read_at(path);
        }
    }
    memset(&rec, 0, sizeof(rec));
    return (file_state(tmp) != 0 || file_state(bak) != 0) ? -1 : 0;
}

/* Record 0250: the uninstall takes up exactly the record its read-only
 * planning parsed (recFrom), by one rename, after the confirmation and
 * the monitor's readings; the file is read again just before and must
 * still hold the same bytes. The parsed record stays in rec; the earlier
 * names go with the final record cleanup. 1 done or nothing to do. */
static int record_take_up(void)
{
    char path[W95_PATH];
    char tmp[W95_PATH];
    char bak[W95_PATH];
    const char *from;
    unsigned char *b;
    DWORD n = 0;
    int same;

    if (recFrom == 0) return 1;
    record_paths(path, tmp, bak);
    from = recFrom == 1 ? tmp : bak;
    b = file_state(from) == 1 ? file_bytes(from, &n) : NULL;
    same = b != NULL && n == recFromLen && memcmp(b, recFromBytes, n) == 0;
    free(b);
    if (!same || !MoveFileA(from, path)) return 0;
    note("w95: record taken up from %s\n", from);
    recFrom = 0;
    return 1;
}

static int record_failed(void)
{
    say("The install's record %s\\%s could not be written: nothing further "
        "is changed.\n", winDir, W95_REC_NAME);
    return INST_EXIT_FAILED;
}

enum { W95_BY_NAME_KEEP_SERIAL = 2 };

static int remove_copies(const char *dir, const char *pattern, int byName,
                          int *failed, int *steps, const char *as);

/* The give-back at an update (design record 0061, section 6.1; question
 * 1471), after this run's installs: the helper's remove job on each
 * controller given back, read again first as the uninstall reads it
 * (inst_w95_un_takes), its line then out of the record; then, for an INF
 * whose controllers are all given back (gbInf) and whose jobs all ended,
 * its copies in INF\OTHER and INF and its image in SYSTEM32\DRIVERS, by the
 * record's hashes of that file alone. Before the first job of such an INF
 * the record marks its give-back pending (W95_REC.Pending), and the mark
 * goes only once its files are taken away, so that a run stopped between
 * takes it up (inst_w95_gb_inf_resume). usbd.sys stays: a controller of
 * this project's stays (inst_w95_plan_out refuses a run that leaves none).
 * allOk: every install job of this run ended installed. */
static int gb_run(int failed, int restart, int steps, int allOk)
{
    char dir[W95_PATH];
    char detail[256];
    static W95_CTL c;
    int classOnly;
    int left[2];
    int verdict;
    int take;
    int i;
    int k;
    int f;
    int s;

    if (!gbAny) {
        return inst_exit_code(0, failed, restart, steps);
    }
    if (failed > 0 || !allOk) {
        /* Question 1477's reason: no give-back after an install of this
         * run did not end installed, which could leave no controller of
         * this project's working. */
        say("Nothing is given back: an install of this run did not succeed. "
            "Run Setup again.\n");
        return inst_exit_code(0, failed, restart, steps);
    }
    left[0] = 0;
    left[1] = 0;
    for (k = 0; k < 2; k++) {
        if (gbInf[k] && !rec.Pending[k]) {
            rec.Pending[k] = 1;
            if (!record_write()) {
                return record_failed();
            }
        }
    }
    for (i = 0; i < nCtl; i++) {
        if (gbAct[i] != W95_GB_REMOVE) {
            continue;
        }
        k = inst_w95_slot(ctls[i].Ctrl.Type);
        memset(&c, 0, sizeof(c));
        inst_copy(c.Id, ctls[i].Id, sizeof(c.Id));
        take = inst_w95_un_takes(ctl_read(&c, &classOnly), c.Service);
        if (take == W95_UN_UNREAD) {
            say("%s: its entry could not be read; not given back.\n", c.Id);
            failed++;
            left[k] = 1;
            continue;
        }
        if (take == W95_UN_REMOVE) {
            say("%s: giving back ...\n",
                ctls[i].Desc[0] ? ctls[i].Desc : ctls[i].Id);
            detail[0] = '\0';
            verdict = ops->HelperJob(INST_DI_REMOVE, c.Id, "", NULL, NULL, 0,
                                     0, detail, sizeof(detail));
            say("  %s%s%s\n", inst_di_verdict_text(verdict),
                detail[0] ? ": " : "", detail);
            if (verdict == INST_DI_V_REMOVED ||
                verdict == INST_DI_V_REMOVED_RESTART) {
                ops->Changed();
            }
            if (verdict != INST_DI_V_NOT_FOUND) {
                inst_w95_count(inst_di_outcome(INST_DI_REMOVE, verdict),
                               &failed, &restart, &steps);
            }
            if (verdict == INST_DI_V_NONE || verdict == INST_DI_V_TIMEOUT ||
                ops->HelperStopped()) {
                say("The helper did not finish, or the run was cancelled: no "
                    "file is taken away, and\nthe record is kept.\n");
                return inst_exit_code(0, failed > 0 ? failed : 1, restart,
                                      steps);
            }
            if (verdict != INST_DI_V_REMOVED &&
                verdict != INST_DI_V_REMOVED_RESTART &&
                verdict != INST_DI_V_NOT_FOUND) {
                left[k] = 1;
                continue;
            }
        } else {
            /* No entry, or another driver on it now: nothing to remove. */
            say("%s: %s; nothing to give back.\n", c.Id,
                take == W95_UN_GONE ? "no entry any more" :
                "its driver is not this project's now");
        }
        inst_w95_rec_unctl(&rec, ctls[i].Id);
        if (!record_write()) {
            return record_failed();
        }
    }
    for (k = 0; k < 2; k++) {
        if (!gbInf[k] || left[k]) {
            continue;
        }
        f = 0;
        s = 0;
        join(dir, sizeof(dir), winDir, "INF\\OTHER");
        remove_copies(dir, "*.INF", 0, &f, &s, infName[k]);
        join(dir, sizeof(dir), winDir, "INF");
        remove_copies(dir, "*.INF", 0, &f, &s, infName[k]);
        join(dir, sizeof(dir), winDir, "SYSTEM32\\DRIVERS");
        remove_copies(dir, imgName[k], 0, &f, &s, imgName[k]);
        failed += f;
        steps += s;
        if (f == 0 && s == 0) {
            rec.Pending[k] = 0;
            if (!record_write()) {
                return record_failed();
            }
        } else {
            say("%s's give-back is not finished: Setup takes it up at its "
                "next run.\n", infName[k]);
        }
    }
    return inst_exit_code(0, failed, restart, steps);
}

/* A value read back equal to what was written. */
static int w95_read_back(HKEY k, const char *name, DWORD type,
                         const void *data, DWORD size)
{
    unsigned char b[INST_TEXT_CHARS + 16];
    DWORD t = 0;
    DWORD n = sizeof(b);

    if (size > sizeof(b) ||
        RegQueryValueExA(k, name, NULL, &t, b, &n) != ERROR_SUCCESS) {
        return 0;
    }
    return t == type && n == size && memcmp(b, data, size) == 0;
}


#define W95_PRN_KEY "System\\CurrentControlSet\\Control\\Print\\Monitors\\USB Printer Port (RDC)"

/* Missing and unreadable registrations are distinct ownership states. */
static int prn_key(int *driver)
{
    HKEY key;
    LONG e;
    char text[64];
    *driver = 0;
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, W95_PRN_KEY, 0, KEY_QUERY_VALUE, &key);
    if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND) return 0;
    if (e != ERROR_SUCCESS) return -1;
    *driver = w95_reg_text(key, "Driver", text, sizeof(text)) &&
              _stricmp(text, "rdcuprmn.dll") == 0;
    if (!*driver) {
        DWORD size = sizeof(text);
        DWORD type;
        e = RegQueryValueExA(key, "Driver", NULL, &type, (BYTE *)text, &size);
        /* Record 0250: only a value that was read can be another's. */
        *driver = e == ERROR_FILE_NOT_FOUND ? 2 :
                  e == ERROR_SUCCESS || e == ERROR_MORE_DATA ? 0 : -1;
    }
    RegCloseKey(key);
    return 1;
}

/* 1 the monitor key has subkeys, 0 none or no key, -1 unreadable. */
static int prn_subkeys(void)
{
    HKEY key;
    DWORD n;
    LONG e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, W95_PRN_KEY, 0, KEY_READ, &key);
    if (absent(e)) return 0;
    if (e != ERROR_SUCCESS) return -1;
    e = RegQueryInfoKeyA(key, NULL, NULL, NULL, &n, NULL, NULL, NULL, NULL,
                         NULL, NULL, NULL);
    RegCloseKey(key);
    return e != ERROR_SUCCESS ? -1 : n != 0;
}

static int prn_owned(void)
{
    char path[W95_PATH];
    char hash[65];
    int driver;
    int key = prn_key(&driver);
    int file;
    int owned = 0;
    sum_path("rdcuprmn.dll", path, sizeof(path));
    file = file_state(path);
    /* A stopped replacement can leave only the recorded rename-aside.
     * put_file restores it; accept no unrecorded backup as ownership. */
    if (file == 0) {
        char *dot = strrchr(path, '.');
        if (dot != NULL) {
            strcpy(dot, ".RD~");
            file = file_state(path);
        }
    }
    if (file == 1) {
        if (!file_hash(path, hash, NULL)) file = -1;
        else owned = inst_w95_rec_ours_as(&rec, "rdcuprmn.dll", hash);
    }
    return inst_w95_prn_owned(key, driver, file, owned, rec.Printer);
}

/* Registration is read back for the next spooler start. The warm call
 * requests AddMonitor; its process exit does not establish a print job. */
static int prn_register(void)
{
    HKEY key;
    LONG e;
    DWORD zero = 0;
    DWORD type;
    DWORD size = sizeof(zero);
    DWORD value;
    char exe[W95_PATH];
    char cmd[W95_PATH * 2 + 64];
    char dll[W95_PATH];
    char shortDll[W95_PATH];
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    DWORD code = 1;
    DWORD len;
    int ok;

    join(exe, sizeof(exe), winDir, "RUNDLL32.EXE");
    sum_path("rdcuprmn.dll", dll, sizeof(dll));
    len = GetShortPathNameA(dll, shortDll, sizeof(shortDll));
    if (len == 0 || len >= sizeof(shortDll) ||
        !inst_w95_prn_cmd(cmd, sizeof(cmd), exe, shortDll)) {
        return 0;
    }

    e = RegCreateKeyExA(HKEY_LOCAL_MACHINE, W95_PRN_KEY, 0, NULL, 0,
                       KEY_QUERY_VALUE | KEY_SET_VALUE, NULL, &key, NULL);
    if (e != ERROR_SUCCESS) return 0;
    e = RegSetValueExA(key, "Driver", 0, REG_SZ,
                      (const BYTE *)"rdcuprmn.dll", sizeof("rdcuprmn.dll"));
    ok = e == ERROR_SUCCESS && w95_read_back(key, "Driver", REG_SZ,
                                             "rdcuprmn.dll", sizeof("rdcuprmn.dll"));
    e = RegQueryValueExA(key, "RdcUsbPrinterResetOnCancel", NULL, &type,
                        (BYTE *)&value, &size);
    if (e == ERROR_FILE_NOT_FOUND) {
        e = RegSetValueExA(key, "RdcUsbPrinterResetOnCancel", 0, REG_DWORD,
                          (const BYTE *)&zero, sizeof(zero));
        if (e != ERROR_SUCCESS ||
            !w95_read_back(key, "RdcUsbPrinterResetOnCancel", REG_DWORD,
                           &zero, sizeof(zero))) ok = 0;
    } else if (e != ERROR_SUCCESS && e != ERROR_MORE_DATA) ok = 0;
    RegCloseKey(key);
    if (!ok) return 0;
    ops->Changed();
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    if (!CreateProcessA(exe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
        return 0;
    if (WaitForSingleObject(pi.hProcess, 30000) == WAIT_OBJECT_0)
        GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return code == 0;
}

/* Record 0250: the monitor's readings and plan. Only an install record
 * that was read is a receipt; an unreadable one stops wherever a key or DLL
 * is there, and the package's bytes (the record-lost fallback) prove
 * nothing. Read-only. */
static char prnProved[W95_PATH];     /* the file prn_plan read as the DLL */
static char prnProvedHash[65];

static int prn_plan(void)
{
    int driver;
    int key;
    int sub = 0;
    int file;
    int owned = 0;
    char path[W95_PATH];
    char hash[65];
    sum_path("rdcuprmn.dll", path, sizeof(path));
    key = prn_key(&driver);
    if (key == 1) {
        sub = prn_subkeys();
        if (driver == 2 && rec.Printer && recState > 0) driver = 1;
    }
    file = file_state(path);
    if (file == 0) {
        /* A stopped replacement can leave only the recorded rename-aside;
         * it is read as the DLL, and restored only once proved. */
        strcpy(strrchr(path, '.'), ".RD~");
        file = file_state(path);
    }
    if (file == 1 && !file_hash(path, hash, NULL)) file = -1;
    inst_copy(prnProved, file == 1 ? path : "", sizeof(prnProved));
    inst_copy(prnProvedHash, file == 1 ? hash : "", sizeof(prnProvedHash));
    if (key == 0 && file == 0) return INST_PM_FORGET;
    if (recState < 0) return INST_PM_STOP;
    if (recState > 0 && file == 1)
        owned = inst_w95_rec_ours_as(&rec, "rdcuprmn.dll", hash);
    return inst_prnmon_plan(key, driver, sub, file,
                            recState > 0 && (rec.Printer || owned), owned);
}

/* Delete the owned registration before its DLL, the plan read again just
 * before: a failed key deletion leaves the DLL and its recorded bytes for a
 * later uninstall. A proved rename-aside is restored first so the caller
 * removes it by its recorded bytes. INST_PM_DLL asks the caller to remove
 * the DLL; INST_PM_STOP or INST_PM_HELD (a failed step is INST_PM_STOP)
 * keeps the record. */
static int prn_unregister(void)
{
    int plan = prn_plan();
    char path[W95_PATH];
    char bak[W95_PATH];
    sum_path("rdcuprmn.dll", path, sizeof(path));
    inst_copy(bak, path, sizeof(bak));
    strcpy(strrchr(bak, '.'), ".RD~");
    if (plan & (INST_PM_STOP | INST_PM_HELD)) return plan;
    /* Only the rename-aside the plan proved is restored, its bytes read
     * again just before against the record. */
    if ((plan & INST_PM_DLL) && _stricmp(prnProved, bak) == 0) {
        char hash[65];
        if (file_state(path) != 0 || !file_hash(bak, hash, NULL) ||
            _stricmp(hash, prnProvedHash) != 0 ||
            !inst_w95_rec_ours_as(&rec, "rdcuprmn.dll", hash) ||
            !MoveFileA(bak, path)) return INST_PM_STOP;
        ops->Changed();
    }
    if (plan & INST_PM_KEY) {
        LONG e = RegDeleteKeyA(HKEY_LOCAL_MACHINE, W95_PRN_KEY);
        if (e != ERROR_SUCCESS && !absent((DWORD)e)) return INST_PM_STOP;
        ops->Changed();
    }
    return plan;
}

static int w95_set_delete(const char *name, int *changed);

/* The machine-wide setting values this run writes (task 19.4): each /set
 * value into Services\RdcUsb, read back, and its name recorded as a SET
 * line, so the uninstall deletes it. 1 every one written (or none asked),
 * 0 one or more refused or not written, -1 the record could not be saved
 * (the caller stops at once). */
static int set_write(const INST_OPTS *o)
{
    INST_ENV env;
    int k;
    int ok = 1;

    if (o->SetCount == 0) {
        return 1;
    }
    w95_env(&env);
    for (k = 0; k < o->SetCount; k++) {
        const INST_VALUE *v = &instValues[o->SetIndex[k]];
        HKEY key;
        LONG e;
        const char *t;
        DWORD val;

        if (!inst_value_allowed(o->SetIndex[k], &env, o->SetValue[k])) {
            say("%s could not be written (it does not apply on Windows "
                "95).\n", v->Name);
            ok = 0;
            continue;
        }
        /* The uninstall record secured before the value is written, so that
         * a value the record cannot hold (its SET lines full) is refused
         * instead of applied and left behind. */
        if (!inst_w95_rec_set(&rec, v->Name)) {
            say("%s could not be written: the install's record cannot hold "
                "it (it records at most %d setting values).\n", v->Name,
                W95_SET_MAX);
            ok = 0;
            continue;
        }
        if (!record_write()) {
            return -1;  /* the record is broken: nothing further is changed */
        }
        if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, INST_MW_KEY, 0, NULL, 0,
                            KEY_SET_VALUE | KEY_QUERY_VALUE, NULL, &key,
                            NULL) != ERROR_SUCCESS) {
            say("%s could not be written (the key HKLM\\%s did not open).\n",
                v->Name, INST_MW_KEY);
            ok = 0;
            continue;
        }
        if (v->Kind == INST_VK_TEXT) {
            t = o->SetText[k];
            if (t[0] == '\0') {
                t = "auto";
            }
            e = RegSetValueExA(key, v->Name, 0, REG_SZ, (const BYTE *)t,
                               (DWORD)strlen(t) + 1);
            if (e == ERROR_SUCCESS &&
                !w95_read_back(key, v->Name, REG_SZ, t,
                               (DWORD)strlen(t) + 1)) {
                e = ERROR_INVALID_DATA;
            }
        } else {
            val = (DWORD)o->SetValue[k];
            e = RegSetValueExA(key, v->Name, 0, REG_DWORD, (const BYTE *)&val,
                               sizeof(val));
            if (e == ERROR_SUCCESS &&
                !w95_read_back(key, v->Name, REG_DWORD, &val, sizeof(val))) {
                e = ERROR_INVALID_DATA;
            }
        }
        RegCloseKey(key);
        if (e != ERROR_SUCCESS) {
            say("%s could not be written (error %ld).\n", v->Name, (long)e);
            ok = 0;
            continue;
        }
        ops->Changed();
        say("%s set for all controllers (it takes effect when the drivers "
            "next start).\n", v->Name);
    }
    return ok;
}

/* /defaults (task 19.4) drops a SET line after clearing its value.
 * A pending opt-out owns the network setting and saves its replacement. */
static int set_defaults_clear(void)
{
    int i = 0;
    int ok = 1;

    while (i < rec.SetCount) {
        const char *name = rec.SetName[i];

        if (inst_set_off_any(name)) {
            i++;                /* a choice, no value */
            continue;
        }
        if (inst_eq(name, RETIRED_NET_VALUE)) {
            int mode;
            int mw;

            if (nativeNet.Write && !nativeNet.Value) {
                i++;
                continue;
            }
            mw = net_machine_mode();
            if (mw == -2 ||
                (mw >= 0 && mw != 2 &&
                 (!net_driver_modes(&mode, W95_NET_READ, NULL) || mode == 2))) {
                ok = 0;
                i++;
                continue;
            }
        }
        if (w95_set_delete(name, NULL)) {
            inst_w95_rec_unset(&rec, name);
        } else {
            ok = 0;
            i++;
        }
    }
    return ok;
}

/* Check existing ownership before recording the new audio package hashes. */
static int audio_owned_path(const char *name, const char *path)
{
    char hash[65];
    int state = file_state(path);

    return state == 0 || (state == 1 && file_hash(path, hash, NULL) &&
                         inst_w95_rec_ours_as(&rec, name, hash));
}

static int audio_record(void)
{
    char path[W95_PATH];
    char hash[65];
    char *dot;
    int i;

    for (i = 0; i < W95_AUDIO_FILES; i++) {
        sum_path(audioName[i], path, sizeof(path));
        if (!audio_owned_path(audioName[i], path)) {
            break;
        }
        dot = strrchr(path, '.');
        strcpy(dot, ".RD~");
        if (!audio_owned_path(audioName[i], path)) {
            break;
        }
        strcpy(dot, ".RD$");
        if (!audio_owned_path(audioName[i], path) ||
            !file_hash(audioSrc[i], hash, NULL) ||
            _stricmp(hash, audioHash[i]) != 0) {
            break;
        }
    }
    if (i != W95_AUDIO_FILES) {
        say("%s: the USB audio and MIDI source or destination is unreadable, "
            "changed, or unowned.\n", audioName[i]);
        return 0;
    }
    for (i = 0; i < W95_AUDIO_FILES; i++) {
        if (!inst_w95_rec_sum(&rec, audioName[i], audioHash[i])) {
            return record_full();
        }
    }
    return 1;
}

static int audio_install(void)
{
    char path[W95_PATH];
    char hash[65];
    int i;

    /* An INF becomes visible only after both images are in place. */
    for (i = 0; i < W95_AUDIO_FILES; i++) {
        int ok;

        sum_path(audioName[i], path, sizeof(path));
        ok = i < W95_AUDIO_IMAGES ?
             put_file_checked(audioSrc[i], path, audioHash[i]) :
             put_inf_expected(audioName[i], audioSrc[i], path, audioHash[i]);
        if (!ok || !file_hash(path, hash, NULL) ||
            _stricmp(hash, audioHash[i]) != 0) {
            say("%s could not be installed. Run Setup again.\n", path);
            return 0;
        }
        ops->Changed();
        say("%s: installed\n", path);
    }
    return 1;
}

/* A Bindings value name is an Enum instance ID. Its data is irrelevant. */
static int net_binding_used(HKEY parent, const char *binding)
{
    HKEY key;
    DWORD i;
    int used = 0;
    LONG e = RegOpenKeyExA(parent, "Bindings", 0, KEY_QUERY_VALUE, &key);

    if (e != ERROR_SUCCESS) {
        return absent(e) ? 0 : -1;
    }
    for (i = 0;; i++) {
        char name[INST_ID_CHARS];
        DWORD n = sizeof(name);

        e = RegEnumValueA(key, i, name, &n, NULL, NULL, NULL, NULL);
        if (e != ERROR_SUCCESS) {
            used = e == ERROR_NO_MORE_ITEMS ? 0 : -1;
            break;
        }
        if (inst_eq(name, binding)) {
            used = 1;
            break;
        }
    }
    RegCloseKey(key);
    return used;
}

/* Follow Enum instances, including absent hardware. Exclude the instance
 * being removed when checking either Bindings or Driver references. */
static int net_reference_used(HKEY parent, int depth, const char *const *owner,
                              const char *binding, const char *driver)
{
    DWORD i;
    int found = 0;

    if (depth == 0) {
        char value[INST_DRIVER_BYTES];
        int r;

        if (owner != NULL) {
            return 0;
        }
        if (driver == NULL) {
            return net_binding_used(parent, binding);
        }
        r = w95_reg_text(parent, "Driver", value, sizeof(value));
        return r > 0 ? inst_eq(driver, value) : r;
    }
    for (i = 0;; i++) {
        char name[INST_ID_CHARS];
        DWORD n = sizeof(name);
        HKEY key;
        int used;
        LONG e = RegEnumKeyExA(parent, i, name, &n, NULL, NULL, NULL, NULL);

        if (e == ERROR_NO_MORE_ITEMS) {
            return found;
        }
        if (e != ERROR_SUCCESS) {
            return -1;
        }
        e = RegOpenKeyExA(parent, name, 0, KEY_READ, &key);
        if (driver == NULL && absent(e)) {
            continue;
        }
        if (e != ERROR_SUCCESS) {
            return -1;
        }
        used = net_reference_used(key, depth - 1,
                                   owner != NULL && inst_eq(name, *owner) ?
                                   owner + 1 : NULL, binding, driver);
        RegCloseKey(key);
        if (used < 0 || (used > 0 && driver == NULL)) {
            return used;
        }
        /* A shared Driver link still requires a readable walk. */
        if (used > 0) {
            found = 1;
        }
    }
}

static int net_remove_key(HKEY parent, const char *path, int *changed)
{
    LONG e = RegDeleteKeyA(parent, path);

    if (e == ERROR_SUCCESS) {
        ops->Changed();
        *changed = 1;
    }
    return e == ERROR_SUCCESS || absent(e);
}

/* A binding value names the protocol's Enum instance. Its Driver names
 * the NetTrans key. Keep that link on a failed class delete for retry. */
static int remove_net_protocol(HKEY root, const char *const *owner,
                               const char *binding, int *changed)
{
    static const char classPrefix[] = "NetTrans\\";
    const char *slash = strchr(binding, '\\');
    char path[sizeof("Enum\\Network\\") + INST_ID_CHARS];
    char device[INST_ID_CHARS];
    const char *protocol[3];
    char driver[INST_DRIVER_BYTES];
    const char *classNumber = driver + sizeof(classPrefix) - 1;
    char classPath[INST_DRIVER_PATH_CHARS];
    HKEY key;
    LONG e;
    int r;

    if (slash == NULL || slash == binding ||
        strlen(slash + 1) != 4 || strspn(slash + 1, "0123456789") != 4) {
        return 1;
    }
    join(path, sizeof(path), "Enum\\Network", binding);
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &key);
    if (e != ERROR_SUCCESS) {
        return absent(e);
    }
    r = w95_reg_text(key, "Driver", driver, sizeof(driver));
    RegCloseKey(key);
    if (r < 0) {
        return 0;
    }
    if (!r || !inst_starts(driver, classPrefix) || strlen(classNumber) != 4 ||
        strspn(classNumber, "0123456789") != 4 ||
        !inst_driver_key_path(classPath, sizeof(classPath), 0, driver)) {
        return 1;
    }
    r = net_reference_used(root, 3, owner, binding, NULL);
    if (r != 0) {
        return r > 0;
    }
    memcpy(device, binding, slash - binding);
    device[slash - binding] = '\0';
    protocol[0] = "Network";
    protocol[1] = device;
    protocol[2] = slash + 1;
    r = net_reference_used(root, 3, protocol, NULL, driver);
    return r >= 0 &&
           (r > 0 || net_remove_key(HKEY_LOCAL_MACHINE, classPath, changed)) &&
           net_remove_key(HKEY_LOCAL_MACHINE, path, changed);
}

static int remove_net_protocols(HKEY node, const char *instance, int *changed)
{
    const char *owner[3];
    HKEY bindings;
    HKEY root;
    DWORD i;
    int ok = 1;
    LONG e = RegOpenKeyExA(node, "Bindings", 0, KEY_QUERY_VALUE, &bindings);

    if (e != ERROR_SUCCESS) {
        return absent(e);
    }
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Enum", 0, KEY_READ, &root);
    if (e != ERROR_SUCCESS) {
        RegCloseKey(bindings);
        return 0;
    }
    owner[0] = "RDCUCM";
    owner[1] = "TBNET";
    owner[2] = instance;
    for (i = 0;; i++) {
        char binding[INST_ID_CHARS];
        DWORD n = sizeof(binding);

        e = RegEnumValueA(bindings, i, binding, &n, NULL, NULL, NULL, NULL);
        if (e != ERROR_SUCCESS) {
            ok = e == ERROR_NO_MORE_ITEMS;
            break;
        }
        if (!remove_net_protocol(root, owner, binding, changed)) {
            ok = 0;
            break;
        }
    }
    RegCloseKey(root);
    RegCloseKey(bindings);
    return ok;
}

/* Delete the class key first so a failed delete leaves the Enum link
 * available on retry. Windows 95's RegDeleteKey also deletes subkeys. */
static int remove_net_nodes(int native, int recorded, int *changed)
{
    static const char branch[] = "Enum\\RDCUCM\\TBNET";
    HKEY parent;
    DWORD index = 0;
    int ok = 1;
    LONG e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, branch, 0, KEY_READ, &parent);

    if (e != ERROR_SUCCESS) {
        return absent(e);
    }
    for (;;) {
        char instance[INST_ID_CHARS];
        DWORD n = sizeof(instance);
        char hw[1024];
        char driver[INST_DRIVER_BYTES];
        char path[INST_DRIVER_PATH_CHARS];
        HKEY node;
        int r;

        e = RegEnumKeyExA(parent, index, instance, &n, NULL, NULL, NULL, NULL);
        if (e == ERROR_NO_MORE_ITEMS) {
            break;
        }
        if (e != ERROR_SUCCESS) {
            ok = 0;
            break;
        }
        index++;
        e = RegOpenKeyExA(parent, instance, 0, KEY_READ, &node);
        if (e != ERROR_SUCCESS) {
            if (!absent(e)) ok = 0;
            continue;
        }
        r = w95_reg_text(node, "HardwareID", hw, sizeof(hw));
        if (r <= 0 || !inst_msz_has(hw, inst_ids_split(hw, sizeof(hw)),
                                   "RDCUCM\\TBNET")) {
            RegCloseKey(node);
            if (r < 0) ok = 0;
            continue;
        }
        r = w95_reg_text(node, "Driver", driver, sizeof(driver));
        RegCloseKey(node);
        if (r < 0) {
            ok = 0;
            continue;
        }
        if (r > 0 && strlen(driver) == 8 && inst_starts(driver, "Net\\") &&
            strspn(driver + 4, "0123456789") == 4 &&
            inst_driver_key_path(path, sizeof(path), 0, driver)) {
            HKEY binding;
            char loader[32];
            char image[32];
            int owned = recorded;

            e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &binding);
            if (e == ERROR_SUCCESS) {
                int l = w95_reg_text(binding, "DevLoader", loader, sizeof(loader));
                int m = w95_reg_text(binding, native ? "DeviceVxDs" : "NTMPDriver",
                                     image, sizeof(image));

                RegCloseKey(binding);
                if (l < 0 || m < 0) {
                    ok = 0;
                    continue;
                }
                if (native || l > 0 || m > 0) {
                    owned = l > 0 && m > 0 &&
                            inst_eq(loader, native ? "*ndis" : "*WDMKIT") &&
                            inst_eq(image, native ? netImage95 : retiredNetImage);
                }
            } else if (!absent(e)) {
                ok = 0;
                continue;
            } else if (native) {
                /* An orphaned link may remain after a failed node delete. */
                owned = 1;
            }
            if (!owned) {
                continue;
            }
            if (native) {
                e = RegOpenKeyExA(parent, instance, 0, KEY_READ, &node);
                if (e == ERROR_SUCCESS) {
                    r = remove_net_protocols(node, instance, changed);
                    RegCloseKey(node);
                } else {
                    r = absent(e);
                }
                if (!r) {
                    ok = 0;
                    continue;
                }
            }
            if (!net_remove_key(HKEY_LOCAL_MACHINE, path, changed)) {
                ok = 0;
                continue;
            }
        } else if (!recorded) {
            continue;
        }
        e = RegDeleteKeyA(parent, instance);
        if (e == ERROR_SUCCESS || absent(e)) {
            index--;
            if (e == ERROR_SUCCESS) {
                ops->Changed();
                *changed = 1;
            }
        } else {
            ok = 0;
        }
    }
    RegCloseKey(parent);
    return ok;
}

/* Retire the miniport without treating any other INF or image as ours. */
static void remove_retired_net(int *failed, int *steps, int *restart)
{
    char dir[W95_PATH];
    int changed = 0;
    int recorded = retired_net_recorded();

    if (!remove_net_nodes(0, recorded, &changed)) {
        say("The retired Thunderbolt networking adapter could not be removed; run Setup again.\n");
        (*failed)++;
    }
    *restart |= changed;
    if (!recorded) {
        return;
    }
    join(dir, sizeof(dir), winDir, "INF\\OTHER");
    changed |= remove_copies(dir, "*.INF", 0, failed, steps, retiredNetInf);
    join(dir, sizeof(dir), winDir, "INF");
    changed |= remove_copies(dir, "*.INF", 0, failed, steps, retiredNetInf);
    join(dir, sizeof(dir), winDir, "SYSTEM32\\DRIVERS");
    changed |= remove_copies(dir, retiredNetImage, 0, failed, steps, retiredNetImage);
    if (!native_net_recorded()) {
        int mode;

        if (!net_driver_modes(&mode, W95_NET_RETIRE, &changed)) {
            (*failed)++;
        }
        if (!*failed && !*steps && mode != 2 && !nativeNet.Write &&
            inst_w95_rec_has_set(&rec, RETIRED_NET_VALUE)) {
            if (w95_set_delete(RETIRED_NET_VALUE, &changed)) {
                inst_w95_rec_unset(&rec, RETIRED_NET_VALUE);
            } else {
                (*failed)++;
            }
        }
    }
    *restart |= changed;
    rec.NetSet = *failed != 0 || *steps != 0;
}

static int native_net_stage(void)
{
    char source[W95_PATH];
    char target[W95_PATH];
    char hash[2][65];
    const char *names[2];
    int i;

    names[0] = netImage95;
    names[1] = netInf95;
    for (i = 0; i < 2; i++) {
        src95(source, sizeof(source), names[i]);
        if (!file_hash(source, hash[i], NULL) ||
            !inst_w95_rec_sum(&rec, names[i], hash[i])) {
            return 0;
        }
    }
    if (!record_write()) {
        return 0;
    }
    for (i = 0; i < 2; i++) {
        src95(source, sizeof(source), names[i]);
        sum_path(names[i], target, sizeof(target));
        if (!put_file_checked(source, target, hash[i])) {
            return 0;
        }
        ops->Changed();
    }
    return 1;
}

static int native_net_commit(void)
{
    DWORD value = (DWORD)nativeNet.Value;
    int mode;
    HKEY k;
    LONG e;

    if (!nativeNet.Write) {
        return 1;
    }
    if (!inst_w95_rec_set(&rec, RETIRED_NET_VALUE) || !record_write()) {
        return 0;
    }
    if (!value && !net_driver_modes(&mode, W95_NET_OPT_OUT, NULL)) {
        return 0;
    }
    e = RegCreateKeyExA(HKEY_LOCAL_MACHINE, INST_MW_KEY, 0, NULL, 0,
                        KEY_SET_VALUE | KEY_QUERY_VALUE, NULL, &k, NULL);
    if (e != ERROR_SUCCESS) {
        return 0;
    }
    mode = net_write_mode(k, value);
    RegCloseKey(k);
    return mode;
}

/* Check the destination and the file put_file sets aside before recording
 * the new package or publishing an INF that SETUPX can use. put_file's
 * temporary .RD$ is not looked at: a cut copy leaves it partial, and
 * put_file writes it again. 0 with the file in path (W95_PATH bytes) when
 * one is not a recorded port driver of ours. */
static int serial_port_ready(int *replace, char *path, const char *sourceHash)
{
    static const char *const names[] = { "rdcusrpd.vxd", "rdcusrpd.RD~" };
    char hash[65];
    size_t i;

    for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        int state;

        join(path, W95_PATH, winDir, "SYSTEM");
        join(path, W95_PATH, path, names[i]);
        state = file_state(path);
        if (state == 0) continue;
        if (state != 1 || !file_hash(path, hash, NULL) ||
            !inst_w95_rec_ours_as(&rec, serialPortName, hash)) return 0;
        if (!inst_eq(hash, sourceHash)) *replace = 1;
    }
    return 1;
}

/* The copy an earlier install put in SYSTEM32\DRIVERS, and what put_file
 * may have left beside it, by their recorded bytes. target, when given, is
 * the stand-in in use and is not taken away. */
static void hid_legacy_remove(const char *target, int *failed, int *steps)
{
    static const char *const names[] = {
        "hidclass.sys", "hidclass.RD~", "hidclass.RD$" };
    char dir[W95_PATH];
    char path[W95_PATH];
    int oldFailed = *failed;
    int oldSteps = *steps;
    int i;

    if (!sum_recorded(clsExtraName)) return;
    join(dir, sizeof(dir), winDir, "SYSTEM32\\DRIVERS");
    sum_path(clsExtraName, path, sizeof(path));
    for (i = target != NULL && hid_same(path, target); i < 3; i++)
        remove_copies(dir, names[i], 0, failed, steps, clsExtraName);
    if (*failed == oldFailed && *steps == oldSteps)
        inst_w95_rec_sum_prune(&rec, clsExtraName, NULL, 0);
}

static void hid_remove_folder(const char *path)
{
    char dir[W95_PATH], full[W95_PATH], system[W95_PATH];
    char *base;
    DWORD n;
    UINT len;

    inst_copy(dir, path, sizeof(dir));
    base = strrchr(dir, '\\');
    if (base == NULL || base <= dir + 2) return;
    *base = '\0';
    n = GetFullPathNameA(dir, sizeof(full), full, &base);
    if (n == 0 || n >= sizeof(full) || inst_eq(full, winDir)) return;
    len = GetSystemDirectoryA(system, sizeof(system));
    if (len == 0 || len >= sizeof(system) || inst_eq(full, system)) return;
    if (RemoveDirectoryA(full)) ops->Changed();
}

/* A file proved ours, deleted. 0 with the step said and counted. */
static int hid_delete(const char *path, int *steps)
{
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    if (DeleteFileA(path)) {
        ops->Changed();
        return 1;
    }
    say("%s could not be removed (error %lu): delete it after the "
        "restart.\n", path, (unsigned long)GetLastError());
    (*steps)++;
    return 0;
}

/* The receipted file. 1 nothing of it is left to remove. */
static int hid_remove(int *failed, int *steps)
{
    const char *path = rec.HidPath;
    char hash[65];

    if (!path[0]) return 1;
    if (file_state(path) != 0) {
        if (!file_hash(path, hash, NULL)) {
            say("%s could not be read: left as it is.\n", path);
            (*failed)++;
            return 0;
        }
        if (!inst_eq(hash, rec.HidHash)) {
            say("hidclass.sys: kept (%s).\n", path);
            return 1;
        }
        if (!hid_delete(path, steps)) return 0;
        say("hidclass.sys: removed (%s).\n", path);
    }
    hid_remove_folder(path);
    return 1;
}

/* put_file_checked's name beside the stand-in: '~' the file set aside, '$'
 * the new one before its rename. */
static void hid_beside(char *out, const char *path, int last)
{
    inst_copy(out, path, W95_PATH);
    strcpy(strrchr(out, '.'), ".RD$");
    out[strlen(out) - 1] = (char)last;
}

/* Settle a publication the HIDN row names: the file set aside is put back
 * where nothing took its place, the leftovers go, and the row that still
 * describes the stand-in becomes the receipt. A folder's former copy is
 * removed only once the new one is there. With published 0, this run's
 * publication failed: the new bytes at the path are not Setup's. 1 settled;
 * 0 what is left stays covered by both rows, the reason said and counted. */
static int hid_settle(int published, int *failed, int *steps)
{
    const char *path = rec.HidNextPath;
    char beside[W95_PATH];
    char hash[65];
    char at[65];
    int state;
    int there;

    if (!path[0]) return 1;
    there = file_state(path);
    if (there < 0 || (there == 1 && !file_hash(path, at, NULL))) {
        say("%s could not be read: left as it is.\n", path);
        (*failed)++;
        return 0;
    }
    hid_beside(beside, path, '~');
    state = file_state(beside);
    if (state < 0 || (state == 1 && !file_hash(beside, hash, NULL))) {
        say("%s could not be read: left as it is.\n", beside);
        (*failed)++;
        return 0;
    }
    /* The set-aside file is Setup's only beside the receipt's own path. */
    if (state == 1 && inst_eq(hash, rec.HidHash) &&
        hid_same(path, rec.HidPath)) {
        if (there == 0) {
            if (!MoveFileA(beside, path)) {
                say("hidclass.sys could not be put in %s: USB HID is "
                    "skipped.\n", path);
                (*failed)++;
                return 0;
            }
            ops->Changed();
        } else if (!hid_delete(beside, steps)) {
            return 0;
        }
    }
    /* No .RD$ was there when the row was saved, so a partial one is
     * Setup's too. Once the new bytes are at the path the rename has used
     * Setup's up: a .RD$ there then is someone else's. */
    hid_beside(beside, path, '$');
    state = file_state(beside);
    if (state < 0) {
        say("%s could not be read: left as it is.\n", beside);
        (*failed)++;
        return 0;
    }
    if (state == 1 && !(there == 1 && inst_eq(at, rec.HidNextHash)) &&
        !hid_delete(beside, steps)) return 0;
    if (published && there == 1 && inst_eq(at, rec.HidNextHash)) {
        if (!hid_same(path, rec.HidPath) && !hid_remove(failed, steps))
            return 0;
        inst_copy(rec.HidPath, path, sizeof(rec.HidPath));
        inst_copy(rec.HidHash, at, sizeof(rec.HidHash));
    }
    rec.HidNextPath[0] = '\0';
    rec.HidNextHash[0] = '\0';
    return 1;
}

/* One file the minidriver's uninstall leaves: 1 where the receipt, or with
 * as a SUM row of that name, covers it. An unreadable one may be covered. */
static int hid_held(const char *path, const char *as)
{
    char hash[65];

    if (file_state(path) == 0) return 0;
    if (!file_hash(path, hash, NULL)) {
        say("%s could not be read: left as it is.\n", path);
        return 1;
    }
    if (as != NULL ? !inst_w95_rec_ours_as(&rec, as, hash) :
        !inst_eq(hash, rec.HidHash)) return 0;
    say("hidclass.sys: kept (%s).\n", path);
    return 1;
}

/* The minidriver stays at the uninstall, so Setup's stand-ins stay with it.
 * 1 where a row still has to go on naming one, or an open publication. */
static int hid_hold(void)
{
    char path[W95_PATH];
    char beside[W95_PATH];
    int held = rec.HidNextPath[0] != '\0';

    if (rec.HidPath[0]) held |= hid_held(rec.HidPath, NULL);
    if (sum_recorded(clsExtraName)) {
        sum_path(clsExtraName, path, sizeof(path));
        held |= hid_held(path, clsExtraName);
        hid_beside(beside, path, '~');
        held |= hid_held(beside, clsExtraName);
        hid_beside(beside, path, '$');
        held |= hid_held(beside, clsExtraName);
    }
    return held;
}

/* put_file_checked takes both names beside the stand-in for its own. In
 * WINWDM's folder one is Setup's only where a row proves it: HIDN's are
 * settled by now, and a SUM row proves put_file's in SYSTEM32\DRIVERS. */
static int hid_beside_free(const char *path)
{
    char beside[W95_PATH], legacy[W95_PATH], hash[65];
    int i;

    for (i = 0; i < 2; i++) {
        hid_beside(beside, path, i ? '$' : '~');
        if (file_state(beside) == 0) continue;
        sum_path(clsExtraName, legacy, sizeof(legacy));
        if (!hid_same(path, legacy) || !file_hash(beside, hash, NULL) ||
            !inst_w95_rec_ours_as(&rec, clsExtraName, hash)) return 0;
    }
    return 1;
}

/* Publish the dependency before the minidriver's INF becomes visible. Its
 * row is saved first, so that a stop at any point leaves files the next run
 * or the uninstall knows. path is the stand-in's. 1 usable, 0 not, -1 the
 * record could not be saved. */
static int hid_install(char *path, int *failed, int *steps)
{
    char package[65];
    char hash[65];
    int settled = hid_settle(1, failed, steps);
    int decision;
    int put;

    if (!clsInfThere[0] || !clsHid) return 0;
    decision = hid_probe(path, package, 0);
    if (decision == HID_UNREAD) {
        (*failed)++;
        return 0;
    }
    if (decision == HID_SKIP || decision == HID_KEEP)
        return decision == HID_KEEP;
    if (settled && hid_beside_free(path)) {
        inst_copy(rec.HidNextPath, path, sizeof(rec.HidNextPath));
        inst_copy(rec.HidNextHash, package, sizeof(rec.HidNextHash));
        if (!record_write()) return -1;
        /* put_file_checked replaces the file it finds: it must still be the
         * one probed. One that appears later fails its rename. */
        put = (decision == HID_PUT ? file_state(path) == 0 :
               file_hash(path, hash, NULL) && inst_eq(hash, rec.HidHash)) &&
              put_file_checked(clsExtraSrc, path, package);
        if (put) {
            say("hidclass.sys: put in %s.\n", path);
            ops->Changed();
        }
        (void)hid_settle(put, failed, steps);
        if (!record_write()) return -1;
        if (put) return 1;
    }
    if (file_hash(path, hash, NULL))
        return hid_kept(path, hash, package, 0) == HID_KEEP;
    say("hidclass.sys could not be put in %s: USB HID is skipped.\n", path);
    (*failed)++;
    return 0;
}

/* A set the user left out that an earlier run installed (design record 0057,
 * section 19): its devices, the printer monitor's registration, then its
 * INFs with SETUPX's copies of them and its images, each while it holds
 * recorded bytes. What stays keeps its sums, so that the next run takes it
 * up. */
static void set_remove(int set, int *failed, int *steps, int *restart)
{
    static const char *const infDirs[] = { "INF\\OTHER", "INF" };
    static const char *const temps[] = { ".RD~", ".RD$" };
    char dir[W95_PATH];
    char temp[16];
    int prn = 0;
    int v;
    int i;
    int k;

    say("%s: taken away ...\n", inst_set_label(set));
    if (set == INST_SET_PRN) {
        prn = prn_plan();
        if (prn & (INST_PM_STOP | INST_PM_HELD)) {
            say("  USB Printer Port (RDC) is in use or cannot be read: the "
                "printer driver is kept. Run Setup again later.\n");
            (*steps)++;
            return;
        }
    }
    v = set == INST_SET_PRN && prn_monitor_left() ? 1 :
        ops->RemoveDevices(set, restart);
    if (v <= 0) {
        say("  Not every device could be removed: its files are kept. "
            "Restart Windows, then run Setup again.\n");
        (*steps)++;
        return;
    }
    if (set == INST_SET_PRN) {
        prn = prn_unregister();
        if (prn & (INST_PM_STOP | INST_PM_HELD)) {
            say("  USB Printer Port (RDC) could not be removed: the printer "
                "driver is kept. Run Setup again later.\n");
            (*steps)++;
            return;
        }
        if (prn & INST_PM_KEEP) {
            say("  USB Printer Port (RDC) or rdcuprmn.dll is not this "
                "package's: left.\n");
        }
        rec.Printer = 0;
    }
    for (i = 0; i < 5 && setFiles[set][i] != NULL; i++) {
        const char *name = setFiles[set][i];
        const char *dot = strrchr(name, '.');
        char *cut;

        if (!sum_recorded(name)) {
            continue;
        }
        if (_stricmp(dot, ".inf") == 0) {
            for (k = 0; k < 2; k++) {
                join(dir, sizeof(dir), winDir, infDirs[k]);
                remove_copies(dir, "*.INF", 0, failed, steps, name);
            }
        }
        sum_path(name, dir, sizeof(dir));
        cut = strrchr(dir, '\\');
        if (cut == NULL) {
            continue;
        }
        *cut = '\0';
        /* A port monitor that stays keeps its file; what a stopped run left
         * beside it goes. */
        if (_stricmp(dot, ".inf") != 0 &&
            (!(prn & INST_PM_KEEP) || _stricmp(name, "rdcuprmn.dll") != 0)) {
            remove_copies(dir, name, 0, failed, steps, name);
        }
        for (k = 0; k < 2; k++) {
            inst_copy(temp, name, sizeof(temp));
            strcpy(strrchr(temp, '.'), temps[k]);
            remove_copies(dir, temp, 0, failed, steps, name);
        }
    }
    *restart = 1;
}

/* Windows does not ask again for a device that it keeps an entry for
 * without a driver, so the entries of devices this set serves go. In every
 * run that installs it, so that the run after a failed one does it too. A failure
 * is said and leaves the install as it is. */
static void set_clear_refused(int set, int *steps, int *restart)
{
    const char *inf = set == INST_SET_STOR ? mscInfSrc[0] :
                      clsInfSrc[set == INST_SET_SER ? 1 : 2];
    int n = ops->ClearRefused(inf, restart);

    if (n > 0) {
        say("  %s: Windows looks for the driver of %d USB device%s again "
            "after the restart.\n", inst_set_label(set), n,
            n == 1 ? "" : "s");
        *restart = 1;
    } else if (n < 0) {
        say("  %s: a USB device plugged in before may stay without its "
            "driver. If so, remove it in Device Manager and restart.\n",
            inst_set_label(set));
        (*steps)++;
    }
}

int inst_w95_run(void)
{
    char dir[W95_PATH];
    char to[W95_PATH];
    char hash[65];
    char detail[256];
    int done[W95_INFS];
    int failed = 0;
    int restart = 0;
    int serialReplace = 0;
    int serialStage = cls_in(1);
    int serialSkipped = 0;
    int hidStage;
    char hidPath[W95_PATH];
    int steps = 0;
    int verdict;
    int allOk = 1;
    int newHub = 0;     /* a USB controller installed that was not ours */
    int whole;          /* what stays is in place */
    int i;
    int k;
    DWORD size;

    nInfNew = 0;
    /* What an earlier install recorded is kept: its controllers, and its
     * files' hashes until this run's replace them name by name. */
    recState = record_read(1);
    if (recState < 0) {
        say("The record of an earlier install, %s\\%s, could not be read: "
            "nothing is changed.\nRun the uninstall first, which finds what "
            "was installed by its names.\n", winDir, W95_REC_NAME);
        return INST_EXIT_REFUSED;
    }
    if (ops->Opts->NoPfw &&
        (nativeNet.Value || !net_removal_ready(nativeNet.Write))) {
        return net_pfw_refuse();
    }
    if (serialStage) {
        if (!file_hash(serialPortSrc, hash, NULL)) {
            say("%s could not be read: nothing is changed.\n", serialPortSrc);
            return INST_EXIT_REFUSED;
        }
        if (!serial_port_ready(&serialReplace, to, hash)) {
            say("%s" INST_SERIAL_FOREIGN_IS, to);
            serialStage = 0;
            serialSkipped = 1;
        }
    }
    if (cls_in(2) && !prn_owned()) {
        say("The printer monitor is unowned or unreadable: nothing is changed.\n");
        return INST_EXIT_REFUSED;
    }
    if (cls_in(2)) rec.Printer = 1;
    /* The choice goes into the record with this run's files and before
     * anything is taken away. */
    for (i = 0; i < INST_SETS; i++) {
        if (!set_there(i)) {
            continue;
        }
        if (setOn[i]) {
            inst_w95_rec_unset(&rec, inst_set_off_name(i));
        } else if (!inst_w95_rec_set(&rec, inst_set_off_name(i))) {
            record_full();
            return INST_EXIT_REFUSED;
        }
    }
    rec.InfCount = 0;
    /* A give-back left pending by an earlier run whose INF this run
     * installs again: the INF is needed, the mark goes. */
    for (i = 0; i < nCtl; i++) {
        if (ctls[i].Install && ctls[i].Ctrl.Type != W95_T_CM) {
            rec.Pending[inst_w95_slot(ctls[i].Ctrl.Type)] = 0;
        }
    }
    /* An update first prunes what it can, the same rule as at the end of a
     * run: an update interrupted after its files were put, and so never
     * reached that prune, is taken down to what is still installed before
     * this run's files are added, so a retry neither overflows the record
     * nor fails (design record 0071, section 8). */
    sums_prune();
    if (audioSelected && !audio_record()) {
        say("The USB audio and MIDI files could not be recorded. "
            "Nothing has been changed.\n");
        return INST_EXIT_REFUSED;
    }
    /* The package's INFs and images, by their hashes: the uninstall finds
     * SETUPX's own copies of the INFs by them, and takes an image away
     * only while it is the bytes of one of the packages installed. */
    hidStage = hid_install(hidPath, &failed, &steps);
    if (hidStage < 0) return record_failed();
    if (!package_sums(w95_skip_xhci_inf(), serialStage, hidStage)) {
        return INST_EXIT_FAILED;
    }
    if (!record_write()) {
        return record_failed();
    }
    /* The earlier copy goes once its successor is there and recorded. */
    if (hidStage) {
        int before = failed + steps;

        hid_legacy_remove(hidPath, &failed, &steps);
        if (failed + steps != before) {
            say(W95_HID_LEGACY_SKIP);
            hidStage = 0;
        }
    }
    if (serialStage) {
        int state;

        /* The port driver first, then the INF that names it and last the
         * image: until the image is replaced, an adapter works as it did
         * with the earlier one. */
        sum_path(serialPortName, to, sizeof(to));
        state = file_state(to);
        if (state < 0 ||
            ((state == 0 || serialReplace) && !put_file(serialPortSrc, to))) {
            say("%s could not be put in %s (error %lu).\n", serialPortName,
                winDir, (unsigned long)GetLastError());
            return INST_EXIT_FAILED;
        }
        ops->Changed();
        restart |= state == 0 || serialReplace;
    }
    /* 1. The INFs where Windows 95 looks for one (question 1329). */
    join(dir, sizeof(dir), winDir, "INF\\OTHER");
    CreateDirectoryA(dir, NULL);
    for (i = 0; i < W95_INFS; i++) {
        if ((i == 0 && w95_skip_xhci_inf()) || (i == 2 && !cmInclude)) {
            continue;
        }
        if (i < 2 && gbInf[i]) {
            continue;       /* given back in this run */
        }
        join(to, sizeof(to), dir, infName[i]);
        if (put_inf_new(infName[i], infSrc[i], to)) {
            say("%s: put in %s\n", infName[i], dir);
            ops->Changed();
            if (rec.InfCount < W95_INF_MAX) {
                inst_copy(rec.InfPath[rec.InfCount++], to,
                          sizeof(rec.InfPath[0]));
            }
        } else {
            say("%s could not be put in %s (error %lu).\n", infName[i], dir,
                (unsigned long)GetLastError());
            failed++;
        }
    }
    /* The class drivers' INFs (design record 0071), beside the
     * controllers', so that a device's devnode is matched from them when
     * it appears. */
    for (i = 0; i < (int)(sizeof(clsInfName) / sizeof(clsInfName[0])); i++) {
        if (!cls_in(i) || (i == 1 && !serialStage) ||
            (i == 0 && !hidStage)) {
            continue;
        }
        join(to, sizeof(to), dir, clsInfName[i]);
        if (put_inf_new(clsInfName[i], clsInfSrc[i], to)) {
            say("%s: put in %s\n", clsInfName[i], dir);
            ops->Changed();
            if (rec.InfCount < W95_INF_MAX) {
                inst_copy(rec.InfPath[rec.InfCount++], to,
                          sizeof(rec.InfPath[0]));
            }
        } else {
            say("%s could not be put in %s (error %lu).\n", clsInfName[i],
                dir, (unsigned long)GetLastError());
            failed++;
        }
    }
    /* The storage set's INFs (design record 0071), beside the class
     * drivers', so that a unit's child devnode is matched from rdcumsiw.inf
     * when it appears. */
    for (i = 0; i < 2; i++) {
        if (!set_in(INST_SET_STOR)) {
            break;
        }
        join(to, sizeof(to), dir, mscInfName[i]);
        if (put_inf_new(mscInfName[i], mscInfSrc[i], to)) {
            say("%s: put in %s\n", mscInfName[i], dir);
            ops->Changed();
            if (rec.InfCount < W95_INF_MAX) {
                inst_copy(rec.InfPath[rec.InfCount++], to,
                          sizeof(rec.InfPath[0]));
            }
        } else {
            say("%s could not be put in %s (error %lu).\n", mscInfName[i],
                dir, (unsigned long)GetLastError());
            failed++;
        }
    }
    if (!record_write()) {
        return record_failed();
    }
    /* The older copies of the package's INFs, deleted once the new copies
     * are in place, so their hashes go at the end-of-run prune and the
     * record does not exhaust (design record 0071, section 8). */
    remove_older_infs();
    /* 2. usbd.sys, before any hosted driver starts (design record 0024,
     * section 9): where it is to be placed and is not, no controller is
     * installed. */
    if (usbdHow == W95_USBD_COPY || usbdHow == W95_USBD_REPLACE) {
        const char *at = usbdPath[usbdHow == W95_USBD_COPY ? 0 : usbdWhere];
        join(dir, sizeof(dir), winDir, "SYSTEM32");
        CreateDirectoryA(dir, NULL);
        join(dir, sizeof(dir), dir, "DRIVERS");
        CreateDirectoryA(dir, NULL);
        if (put_file(usbdSrc, at) && file_hash(at, hash, &size)) {
            say("usbd.sys: installed (%s)\n", at);
            ops->Changed();
            rec.Usbd = 1;
            inst_copy(rec.UsbdPath, at, sizeof(rec.UsbdPath));
            inst_copy(rec.UsbdHash, hash, sizeof(rec.UsbdHash));
            rec.UsbdSize = (unsigned long)size;
            note("w95: usbd.sys %s, %lu bytes, %s\n", at,
                 (unsigned long)size, hash);
            if (!record_write()) {
                return record_failed();
            }
        } else {
            say("usbd.sys could not be put in %s (error %lu): no controller "
                "is installed.\n", at, (unsigned long)GetLastError());
            return inst_exit_code(0, 1, 0, 0);
        }
    }
    /* The class drivers' images (design record 0071), where WINWDM.386
     * looks for them (SYSTEM32\DRIVERS, then SYSTEM), before any device is
     * installed. */
    join(dir, sizeof(dir), winDir, "SYSTEM32");
    CreateDirectoryA(dir, NULL);
    join(dir, sizeof(dir), dir, "DRIVERS");
    CreateDirectoryA(dir, NULL);
    for (i = 0; i < (int)(sizeof(clsInfName) / sizeof(clsInfName[0])); i++) {
        if (!cls_in(i) || (i == 0 && !hidStage)) {
            continue;
        }
        if (i == 1) {
            const W95_INF_NEW *nw = inf_new(clsInfName[1]);

            if (!serialStage || nw == NULL || !nw->ok) {
                continue;
            }
        }
        join(to, sizeof(to), dir, clsImgName[i]);
        if (put_file(clsImgSrc[i], to)) {
            say("%s: put in %s\n", clsImgName[i], dir);
            ops->Changed();
        } else {
            say("%s could not be put in %s (error %lu).\n", clsImgName[i],
                dir, (unsigned long)GetLastError());
            failed++;
        }
    }
    if (cls_in(2)) {
        const W95_INF_NEW *nw = inf_new("rdcuprnw.inf");
        char hash[65];
        char pkgHash[65];
        char img[W95_PATH];
        int ok = nw != NULL && nw->ok;
        sum_path("rdcuprn.sys", img, sizeof(img));
        ok = ok && file_hash(img, hash, NULL) &&
             file_hash(clsImgSrc[2], pkgHash, NULL) &&
             _stricmp(hash, pkgHash) == 0;
        sum_path("rdcuprmn.dll", to, sizeof(to));
        if (!ok || !put_file(prnMonSrc, to) ||
            !file_hash(to, hash, NULL) || !file_hash(prnMonSrc, pkgHash, NULL) ||
            _stricmp(hash, pkgHash) != 0 || !prn_register()) {
            say("The printer monitor could not be installed whole.\n");
            failed++;
        }
    }
    if (set_in(INST_SET_STOR)) {
        join(to, sizeof(to), dir, mscImgName);
        if (put_file(mscImgSrc, to)) {
            say("%s: put in %s\n", mscImgName, dir);
            ops->Changed();
        } else {
            say("%s could not be put in %s (error %lu).\n", mscImgName,
                dir, (unsigned long)GetLastError());
            failed++;
        }
        /* The storage port driver file, where the I/O Supervisor loads it
         * for a unit's child devnode (design record 0071). */
        join(to, sizeof(to), winDir, "SYSTEM\\IOSUBSYS");
        CreateDirectoryA(to, NULL);
        join(to, sizeof(to), to, mscPdrName);
        if (put_file(mscPdrSrc, to)) {
            say("%s: put in %s\\SYSTEM\\IOSUBSYS\n", mscPdrName, winDir);
            ops->Changed();
        } else {
            say("%s could not be put in %s\\SYSTEM\\IOSUBSYS (error %lu).\n",
                mscPdrName, winDir, (unsigned long)GetLastError());
            failed++;
        }
    }
    if (cmInclude) {
        char src[W95_PATH];
        src95(src, sizeof(src), imgName[2]);
        join(to, sizeof(to), dir, imgName[2]);
        if (put_file(src, to)) {
            ops->Changed();
        } else {
            say("%s could not be put in %s (error %lu).\n", imgName[2], dir,
                (unsigned long)GetLastError());
            failed++;
            /* Do not bind an NHI to an image this run could not place. */
            (void)inst_w95_cm_plan(ctls, nCtl, 0, &cmBox);
            allOk = 0;
        }
    }
    if (audioSelected) {
        if (!audio_install()) {
            return INST_EXIT_FAILED;
        }
        remove_older_infs();
        restart = 1;
    }
    /* 3. Each ticked controller through the helper (question 1192), each
     * in the record before its job, so that no installed controller is
     * missing from it (the uninstall removes only those this project's
     * driver still runs, inst_w95_un_takes). */
    if (planned > 0 && !ops->HelperReady()) {
        say("No controller is installed: the helper does not work here.\n");
        return inst_exit_code(0, 1, 0, 0);
    }
    done[0] = 0;
    done[1] = 0;
    done[2] = 0;
    for (i = 0; i < nCtl; i++) {
        if (!ctls[i].Install) {
            continue;
        }
        k = inst_w95_slot(ctls[i].Ctrl.Type);
        if (!inst_w95_rec_ctl(&rec, ctls[i].Id) || !record_write()) {
            say("%s: not installed: the record cannot hold it.\n", ctls[i].Id);
            failed++;
            break;
        }
        say("%s: installing from %s ...\n",
            ctls[i].Desc[0] ? ctls[i].Desc : ctls[i].Id, infName[k]);
        detail[0] = '\0';
        /* Model 2: the class route, its class-code model named to the
         * helper (design record 0257). */
        verdict = ops->HelperJob(INST_DI_INSTALL, ctls[i].Id, ctls[i].Desc,
                                 infShort[k],
                                 ctls[i].Model == 2 ?
                                     inst_w95_class_id(ctls[i].Ctrl.Type) :
                                     NULL,
                                 ops->Opts->Force,
                                 inst_w95_nocopy(ctls[i].Ctrl.Type, done) |
                                     inst_w95_nocm(&ctls[i]),
                                 detail, sizeof(detail));
        say("  %s%s%s\n", inst_di_verdict_text(verdict),
            detail[0] ? ": " : "", detail);
        inst_w95_done(ctls[i].Ctrl.Type, verdict == INST_DI_V_INSTALLED ||
                      verdict == INST_DI_V_INSTALLED_RESTART, done);
        if (verdict == INST_DI_V_INSTALLED ||
            verdict == INST_DI_V_INSTALLED_RESTART) {
            ops->Changed();
            newHub |= ctls[i].Ctrl.Type != W95_T_CM &&
                      ctls[i].Ctrl.Owner != STK_O_OURS;
        } else {
            allOk = 0;
        }
        inst_w95_count(inst_di_outcome(INST_DI_INSTALL, verdict), &failed,
                       &restart, &steps);
        if (verdict == INST_DI_V_NONE || verdict == INST_DI_V_TIMEOUT ||
            ops->HelperStopped()) {
            /* Its end not seen, or the run cancelled: no further job. */
            say("No further controller is given to the helper in this "
                "run.\n");
            return inst_exit_code(0, failed, restart, steps);
        }
    }
    if (failed == 0 && pfw_run_mode95() == INST_VSD_SELECTED) {
        int code = ops->PfwRun(INST_VSD_SELECTED, pfwMailbox,
                               pfw_decode_only95());

        failed += code == INST_EXIT_FAILED;
        restart |= code == INST_EXIT_RESTART;
        steps += code == INST_EXIT_STEPS;
    }
    if (!failed && allOk) {
        LONG e = RegDeleteKeyA(HKEY_LOCAL_MACHINE,
            "System\\CurrentControlSet\\Services\\WDMHOST\\Drivers\\rdcunet");

        if (e == ERROR_SUCCESS) {
            ops->Changed();
            restart = 1;
        } else if (!absent(e)) {
            say("The hosted Thunderbolt network driver key could not be removed.\n");
            if (ops->Opts->NoPfw) {
                return net_pfw_refuse();
            }
            failed++;
        }
        if (!failed) {
            remove_retired_net(&failed, &steps, &restart);
            if (failed && ops->Opts->NoPfw) {
                (void)record_write();
                return net_pfw_refuse();
            }
            if (nativeNet.Value && !failed && !steps) {
                if (!native_net_stage()) {
                    say("The Thunderbolt network adapter files could not be staged. Run Setup again.\n");
                    failed++;
                }
            }
        }
    }
    /* Task 19.4: the machine-wide /set values, after the controllers.
     * /defaults clears the recorded ones instead, then drops their SET
     * lines, as the NT route does. */
    if (ops->Opts->Defaults) {
        if (!set_defaults_clear()) {
            if (ops->Opts->NoPfw) {
                (void)record_write();
                return net_pfw_refuse();
            }
            failed++;
        }
        if (!record_write()) {
            return record_failed();
        }
    } else {
        int sw = set_write(ops->Opts);
        if (sw < 0) {
            return record_failed();
        }
        if (sw == 0) {
            failed++;
        }
    }
    if (!failed && allOk && !steps && !native_net_commit()) {
        if (ops->Opts->NoPfw) {
            return net_pfw_refuse();
        }
        say("RdcUsbCmNet could not be saved.\n");
        failed++;
    }
    if (!failed && allOk && !steps && ops->Opts->NoTbNet &&
        !remove_net_nodes(1, 0, &restart)) {
        say("The Thunderbolt network adapter could not be removed. Run Setup again.\n");
        failed++;
    }
    if (!failed && allOk && !steps) {
        restart |= nativeNet.Write;
        if (pfw_run_mode95() == INST_VSD_DESELECTED) {
            int code;

            if (!net_removal_ready(0)) {
                return net_pfw_refuse();
            }
            code = ops->PfwRun(INST_VSD_DESELECTED, 0, 0);
            failed += code == INST_EXIT_FAILED;
            restart |= code == INST_EXIT_RESTART;
            steps += code == INST_EXIT_STEPS;
        }
    }
    /* serialSkipped is not counted: another maker's port driver keeps this
     * package's serial driver out for good, and is no reason to keep a set
     * the user takes away. */
    whole = !failed && !steps && allOk;
    for (i = 0; i < INST_SETS && whole; i++) {
        if (set_in(i) && (i != INST_SET_SER || serialStage)) {
            set_clear_refused(i, &steps, &restart);
        }
    }
    /* The sets left out, once what stays is in place. */
    for (i = 0; i < INST_SETS; i++) {
        if (!set_there(i) || setOn[i] || !set_recorded(i)) {
            continue;
        }
        if (!whole) {
            say("%s: kept for now, because this run did not finish. Run "
                "Setup again.\n", inst_set_label(i));
            continue;
        }
        set_remove(i, &failed, &steps, &restart);
    }
    {
        int code = gb_run(failed, restart, steps + serialSkipped, allOk);

        /* The record's SUM lines, pruned at the end of the run (design
         * record 0071, section 8): a file now this package's bytes keeps
         * its new hash alone, a file gone keeps none, a file still an
         * earlier package's keeps them all for the uninstall. */
        sums_prune();
        if (!record_write()) {
            return record_failed();
        }
        /* A new controller is a change, so the run's end asks for the
         * restart where this code is plain success as well
         * (inst_final). */
        if ((code == INST_EXIT_RESTART || code == INST_EXIT_DONE) &&
            newHub && ops->FirstRelease) {
            join(dir, sizeof(dir), winDir, "INF\\OTHER");
            say("\nAfter the restart, Windows asks for the driver of the USB "
                "root hub, and later\nof each new USB device. In the New "
                "Hardware Found box, leave \"Driver from disk\nprovided by "
                "hardware manufacturer\" selected and choose OK. Then type\n"
                "%s and choose OK. USB does not work until the root\n"
                "hub's box is answered.\n", dir);
        }
        return code;
    }
}

/* ---- the uninstall ---------------------------------------------------------------------- */

/* Each file of dir matching pattern whose bytes are one of the record's
 * SUM hashes, or, with byName (the record lost), whose name is one of the
 * package's own (inst_w95_own_name): deleted. A folder that cannot be
 * listed, or a file of the pattern that cannot be read, leaves the
 * uninstall unfinished (*failed), so that its record is kept. With as (the
 * give-back, design record 0061, section 6.1), only the bytes of the
 * record's files of that name (inst_w95_rec_ours_as). */
static int remove_copies(const char *dir, const char *pattern, int byName,
                          int *failed, int *steps, const char *as)
{
    WIN32_FIND_DATAA fd;
    HANDLE f;
    char find[W95_PATH];
    char path[W95_PATH];
    char hash[65];
    DWORD e;
    int changed = 0;

    join(find, sizeof(find), dir, pattern);
    f = FindFirstFileA(find, &fd);
    if (f == INVALID_HANDLE_VALUE) {
        e = GetLastError();
        if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND &&
            e != ERROR_NO_MORE_FILES) {
            say("%s could not be listed (error %lu).\n", find,
                (unsigned long)e);
            (*failed)++;
        }
        return 0;
    }
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            continue;
        }
        join(path, sizeof(path), dir, fd.cFileName);
        if (byName == W95_BY_NAME_KEEP_SERIAL &&
            inst_eq(fd.cFileName, clsInfName[1])) {
            continue;
        }
        if (!(byName && inst_w95_own_name(fd.cFileName))) {
            if (!file_hash(path, hash, NULL)) {
                say("%s could not be read: left as it is.\n", path);
                (*failed)++;
                continue;
            }
            if (as != NULL ? !inst_w95_rec_ours_as(&rec, as, hash) :
                !inst_w95_rec_ours(&rec, hash)) {
                continue;
            }
            /* SETUPX's copy of the serial INF, under its own name. */
            if (byName == W95_BY_NAME_KEEP_SERIAL &&
                inst_w95_rec_ours_as(&rec, clsInfName[1], hash)) {
                continue;
            }
        }
        SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
        if (DeleteFileA(path)) {
            say("%s: removed\n", path);
            ops->Changed();
            changed = 1;
        } else {
            say("%s could not be removed (error %lu): delete it after the "
                "restart.\n", path, (unsigned long)GetLastError());
            (*steps)++;
        }
    } while (FindNextFileA(f, &fd));
    e = GetLastError();
    FindClose(f);
    if (e != ERROR_NO_MORE_FILES) {
        say("%s could not be listed to its end (error %lu).\n", find,
            (unsigned long)e);
        (*failed)++;
    }
    return changed;
}

/* A machine-wide setting value deleted by name (task 19.4), the key left
 * where it existed before or still holds another value; an empty key is
 * removed. 1 done (or nothing there), 0 failed. */
static int w95_set_delete(const char *name, int *changed)
{
    HKEY k;
    LONG e;
    int ok = 1;

    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, INST_MW_KEY, 0,
                      KEY_SET_VALUE | KEY_QUERY_VALUE, &k);
    if (absent(e)) {
        return 1;
    }
    if (e != ERROR_SUCCESS) {
        say("HKLM\\%s: %s could not be deleted (error %ld).\n", INST_MW_KEY,
            name, (long)e);
        return 0;
    }
    e = RegDeleteValueA(k, name);
    if (e == ERROR_SUCCESS) {
        say("HKLM\\%s\\%s: the saved value was deleted.\n", INST_MW_KEY, name);
        ops->Changed();
        if (changed != NULL) *changed = 1;
    } else if (!absent(e)) {
        say("HKLM\\%s\\%s: the saved value could not be deleted (error "
            "%ld).\n", INST_MW_KEY, name, (long)e);
        ok = 0;
    }
    if (ok) {
        DWORD subkeys = 0;
        DWORD values = 0;
        if (RegQueryInfoKeyA(k, NULL, NULL, NULL, &subkeys, NULL, NULL,
                             &values, NULL, NULL, NULL, NULL) ==
                ERROR_SUCCESS &&
            subkeys == 0UL && values == 0UL) {
            RegCloseKey(k);
            (void)RegDeleteKeyA(HKEY_LOCAL_MACHINE, INST_MW_KEY);
            return ok;
        }
    }
    RegCloseKey(k);
    return ok;
}

static int sum_recorded(const char *name)
{
    int i;

    for (i = 0; i < rec.SumCount; i++) {
        if (_stricmp(rec.SumName[i], name) == 0) return 1;
    }
    return 0;
}

static void audio_remove(int *failed, int *steps)
{
    char dir[W95_PATH];
    char temp[16];
    int i;

    for (i = 0; i < W95_AUDIO_FILES; i++) {
        const char *name = audioName[i];

        if (!sum_recorded(name)) continue;
        join(dir, sizeof(dir), winDir, i < W95_AUDIO_IMAGES ?
             "SYSTEM32\\DRIVERS" : "INF\\OTHER");
        if (i < W95_AUDIO_IMAGES) {
            remove_copies(dir, name, 0, failed, steps, name);
        }
        strcpy(temp, name);
        strcpy(strrchr(temp, '.'), ".RD~");
        remove_copies(dir, temp, 0, failed, steps, name);
        strcpy(strrchr(temp, '.'), ".RD$");
        remove_copies(dir, temp, 0, failed, steps, name);
    }
}

static int uninstall_plan(int take)
{
    int i;

    cmModels[0] = '\0';
    unPlanHeld = 0;
    unByName = 0;
    recState = record_read(take);
    if (recState <= 0) {
        /* The record lost (question 1330): what this package installed is
         * found by its own names, the controllers by this project's
         * driver on them, usbd.sys by its version resource (design record
         * 0024, section 9). */
        say("%s\\%s, the record of this package's install on Windows 95, %s; "
            "Setup looks for other installed drivers by name. "
            "USB audio and MIDI files are left in place.\n", winDir,
            W95_REC_NAME, recState == 0 ? "is not there" :
            "could not be read");
        memset(&rec, 0, sizeof(rec));
        unByName = 1;
        if (!scan()) {
            return INST_EXIT_REFUSED;
        }
        for (i = 0; i < nCtl; i++) {
            if (ctls[i].Ctrl.Owner == STK_O_OURS) {
                inst_w95_rec_ctl(&rec, ctls[i].Id);
            }
        }
        if (package_read(1)) {
            package_sums(0, clsInfThere[1], clsInfThere[0]);
        }
    }
    say("To be removed (Windows 95):\n");
    for (i = 0; i < rec.CtlCount; i++) {
        say("  the driver of %s, where it is this project's\n",
            rec.CtlId[i]);
    }
    say("  the package's INFs in %s\\INF and %s\\INF\\OTHER\n", winDir,
        winDir);
    say("  the drivers' images (rdcuxhci.sys, rdcuehci.sys, rdcuhdu.sys, "
        "rdcuser.sys, rdcucm.sys, rdcunet.sys and rdcumsc.sys) in %s\\SYSTEM32\\DRIVERS, "
        "and the storage\n  port driver file (rdcumsio.pdr) in "
        "%s\\SYSTEM\\IOSUBSYS%s\n", winDir, winDir, unByName ? "" : ", where they "
        "are the\n  bytes of a package installed");
    for (i = 0; i < W95_AUDIO_FILES; i++) {
        if (sum_recorded(audioName[i])) {
            say("  the recorded USB audio and MIDI files, where their bytes match\n");
            break;
        }
    }
    if (sum_recorded(clsExtraName)) say(W95_HID_LEGACY_PLAN, winDir);
    if (rec.HidPath[0]) {
        say("  hidclass.sys (%s), where its bytes match the install record\n",
            rec.HidPath);
    }
    if (rec.HidNextPath[0] && !inst_eq(rec.HidNextPath, rec.HidPath)) {
        say("  hidclass.sys (%s), where its bytes match the install record\n",
            rec.HidNextPath);
    }
    if (rec.Usbd) {
        say("  usbd.sys (%s), where it is still the file this package "
            "put there\n", rec.UsbdPath);
    } else if (unByName) {
        say("  usbd.sys, where its version resource is this project's\n");
    }
    for (i = 0; i < rec.SetCount; i++) {
        if (inst_set_off_any(rec.SetName[i])) {
            continue;
        }
        say("  the saved setting %s (HKLM\\%s)\n", rec.SetName[i],
            INST_MW_KEY);
    }
    if (ops->Opts->List) {
        (void)ops->PfwRun(INST_VSD_UNINSTALL, 0, 0);
        say("(/list: nothing will be changed.)\n");
        return INST_EXIT_DONE;
    }
    unPlanHeld = 1;
    return -1;
}

int inst_w95_uninstall(void)
{
    char dir[W95_PATH];
    char path[W95_PATH];
    char line[64];
    char hash[65];
    char detail[256];
    W95_USBD_SEEN now;
    static W95_CTL c;
    int classOnly;
    int byName;
    int keepSerial;
    int before;
    int plan;
    int failed = 0;
    int restart = 0;
    int steps = 0;
    int verdict;
    int take;
    int prn;
    int i;

    if (!ops->Window) {
        plan = uninstall_plan(0);
        if (plan >= 0) {
            return plan;
        }
    }
    if (!unPlanHeld) {
        return INST_EXIT_REFUSED;
    }
    unPlanHeld = 0;
    byName = unByName;
    if (ops->Opts->Yes) {
        say("/yes given: continuing without typing REMOVE.\n\n");
    } else if (!ops->Ask(INST_Q_REMOVE, "Remove the drivers?\n  REMOVE  "
                         "continue (type the word in capitals)\n  N       "
                         "cancel: nothing is changed (anything else also "
                         "cancels)\n  Enter for [N]: ", line, sizeof(line)) ||
               strcmp(line, "REMOVE") != 0) {
        say("Cancelled: nothing was changed.\n");
        return INST_EXIT_REFUSED;
    }
    /* 0. The printer monitor's readings, before anything changes. */
    prn = prn_plan();
    if (prn & INST_PM_STOP) {
        say("USB Printer Port (RDC) or rdcuprmn.dll cannot be read: nothing is "
            "changed.\n");
        return INST_EXIT_FAILED;
    }
    /* The record a stopped write left under another name is taken up only
     * now, after the confirmation and the monitor's readings (record
     * 0250); planning read it where it was. */
    if (recState > 0 && !record_take_up()) {
        say("The install's record %s\\%s could not be taken up: nothing "
            "further is changed.\n", winDir, W95_REC_NAME);
        return INST_EXIT_FAILED;
    }
    /* A by-name run can read sums from the media without an install record. */
    if (!byName && (sum_recorded(serialPortName) || sum_recorded(clsInfName[1]))) {
        verdict = ops->RemoveDevices(INST_SET_SER, &restart);
        if (verdict <= 0) {
            return inst_exit_code(0, verdict == 0, restart, verdict < 0);
        }
    }
    /* 1. Each controller this package installed and this project's driver
     * still runs, through the helper: so that Windows finds it again at
     * its next start. A controller another driver runs now is left. */
    if (rec.CtlCount > 0 && !ops->HelperReady()) {
        say("The controllers' drivers are not removed: the helper does not "
            "work here.\nNothing else is changed.\n");
        return INST_EXIT_FAILED;
    }
    for (i = 0; i < rec.CtlCount; i++) {
        memset(&c, 0, sizeof(c));
        inst_copy(c.Id, rec.CtlId[i], sizeof(c.Id));
        take = inst_w95_un_takes(ctl_read(&c, &classOnly), c.Service);
        if (!byName && take == W95_UN_OTHER &&
            strncmp(c.Id, "USB\\VID_", 8) == 0 &&
            _stricmp(c.DevLoader, "*WDMKIT") == 0 &&
            _stricmp(c.Service, "libusb0") == 0) {
            join(dir, sizeof(dir), winDir, "SYSTEM32\\DRIVERS\\libusb0.sys");
            if (!file_hash(dir, hash, NULL)) {
                take = W95_UN_UNREAD;
            } else if (inst_w95_rec_ours_as(&rec, "libusb0.sys", hash)) {
                take = W95_UN_REMOVE;
            }
        }
        if (take == W95_UN_GONE) {
            say("%s: no entry any more; nothing to remove.\n", c.Id);
            continue;
        }
        if (take == W95_UN_OTHER) {
            say("%s: its driver is not this project's now (%s); left.\n",
                c.Id, c.Service[0] ? c.Service : "none");
            continue;
        }
        if (take == W95_UN_UNREAD) {
            say("%s: its entry could not be read; left.\n", c.Id);
            failed++;
            continue;
        }
        say("%s: removing ...\n", c.Id);
        detail[0] = '\0';
        verdict = ops->HelperJob(INST_DI_REMOVE, c.Id, "", NULL, NULL, 0, 0,
                                 detail, sizeof(detail));
        say("  %s%s%s\n", inst_di_verdict_text(verdict),
            detail[0] ? ": " : "", detail);
        if (verdict == INST_DI_V_REMOVED ||
            verdict == INST_DI_V_REMOVED_RESTART) {
            ops->Changed();
        }
        if (verdict != INST_DI_V_NOT_FOUND) {
            inst_w95_count(inst_di_outcome(INST_DI_REMOVE, verdict), &failed,
                           &restart, &steps);
        }
        if (verdict == INST_DI_V_NONE || verdict == INST_DI_V_TIMEOUT ||
            ops->HelperStopped()) {
            /* A helper whose end was not seen may still be removing, or
             * the run was cancelled: no file is taken away. */
            say("The helper did not finish, or the run was cancelled: the "
                "files are left, and the\nrecord is kept.\n");
            return inst_exit_code(0, failed > 0 ? failed : 1, restart, steps);
        }
    }
    if (!inst_w95_un_files_go(failed, steps)) {
        /* A controller left unread, or whose removal failed, was cancelled
         * or kept, may still be bound to the images: no file is taken
         * away. */
        say("A controller's driver was not removed: the files are left, and "
            "the\nrecord is kept for the next uninstall.\n");
        return inst_exit_code(0, failed, restart, steps);
    }
    if (!remove_net_nodes(1, 0, &restart)) {
        return inst_exit_code(0, 1, restart, steps);
    }
    {
        int code = ops->PfwRun(INST_VSD_UNINSTALL, 0, 0);

        failed += code == INST_EXIT_FAILED;
        restart |= code == INST_EXIT_RESTART;
        steps += code == INST_EXIT_STEPS;
    }
    /* 2. The INFs, ours and SETUPX's copies of them, by their bytes; the
     * images while they are a package's bytes. */
    join(dir, sizeof(dir), winDir, "SYSTEM\\rdcusrpd.vxd");
    keepSerial = byName && file_state(dir) != 0;
    join(dir, sizeof(dir), winDir, "INF\\OTHER");
    remove_copies(dir, "*.INF", keepSerial ? W95_BY_NAME_KEEP_SERIAL : byName,
                  &failed, &steps, NULL);
    join(dir, sizeof(dir), winDir, "INF");
    remove_copies(dir, "*.INF", keepSerial ? W95_BY_NAME_KEEP_SERIAL : byName,
                  &failed, &steps, NULL);
    join(dir, sizeof(dir), winDir, "SYSTEM32\\DRIVERS");
    if (!byName) remove_copies(dir, "libusb0.sys", 0, &failed, &steps, "libusb0.sys");
    remove_copies(dir, "rdcuxhci.sys", byName, &failed, &steps, NULL);
    remove_copies(dir, "rdcuehci.sys", byName, &failed, &steps, NULL);
    /* Before a restart SETUPX's image may still carry the staging name. */
    remove_copies(dir, "rdcuxhci.tmp", 0, &failed, &steps, "rdcuxhci.sys");
    remove_copies(dir, "rdcuehci.tmp", 0, &failed, &steps, "rdcuehci.sys");
    before = failed + steps;
    remove_copies(dir, "rdcuhdu.sys", byName, &failed, &steps, NULL);
    join(path, sizeof(path), dir, "rdcuhdu.sys");
    if (file_state(path) != 0) {
        /* In use, or not the bytes recorded. The second is not counted
         * above, and the record has to stay for the stand-in's removal. */
        if (hid_hold() && failed + steps == before) steps++;
    } else {
        /* Settling can remove a former stand-in: only once the minidriver
         * is gone. An open publication keeps the record till then. */
        i = hid_settle(1, &failed, &steps);
        if (!byName) hid_legacy_remove(NULL, &failed, &steps);
        if (i) hid_remove(&failed, &steps);
    }
    remove_copies(dir, "rdcucm.sys", byName, &failed, &steps, NULL);
    remove_copies(dir, "rdcunet.sys", byName, &failed, &steps, NULL);
    if (keepSerial) {
        say("rdcuser.sys and rdcuserw.inf are kept with the serial port driver.\n");
    } else {
        remove_copies(dir, "rdcuser.sys", byName, &failed, &steps, "rdcuser.sys");
    }
    remove_copies(dir, "rdcuprn.sys", byName, &failed, &steps, NULL);
    remove_copies(dir, "rdcumsc.sys", byName, &failed, &steps, NULL);
    if (!byName) audio_remove(&failed, &steps);
    join(dir, sizeof(dir), winDir, "SYSTEM\\IOSUBSYS");
    remove_copies(dir, "rdcumsio.pdr", byName, &failed, &steps, NULL);
    /* A lost record never grants ownership of these DLLs by name. */
    join(dir, sizeof(dir), winDir, "SYSTEM");
    remove_copies(dir, netImage95, byName, &failed, &steps, NULL);
    remove_copies(dir, "rdcupg.dll", 0, &failed, &steps, "rdcupg.dll");
    if (!byName) {
        remove_copies(dir, serialPortName, 0, &failed, &steps, serialPortName);
        remove_copies(dir, "rdcusrpd.RD~", 0, &failed, &steps, serialPortName);
        /* A cut copy's .RD$ matches no recorded hash. It is put_file's own
         * and goes with the recorded port driver. */
        join(path, sizeof(path), dir, serialPortName);
        if (sum_recorded(serialPortName) && file_state(path) == 0) {
            join(path, sizeof(path), dir, "rdcusrpd.RD$");
            if (file_state(path) != 0) {
                SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
                if (DeleteFileA(path)) {
                    say("%s: removed\n", path);
                    ops->Changed();
                } else {
                    say("%s could not be removed (error %lu): delete it after the "
                        "restart.\n", path, (unsigned long)GetLastError());
                    steps++;
                }
            }
        }
    }
    prn = prn_unregister();
    if (prn & INST_PM_DLL) {
        remove_copies(dir, "rdcuprmn.dll", 0, &failed, &steps, "rdcuprmn.dll");
    }
    if (prn & INST_PM_HELD) {
        say("USB Printer Port (RDC) has subkeys: it and rdcuprmn.dll are kept.\n");
        failed++;
    } else if (prn & INST_PM_STOP) {
        say("The printer monitor registration is unowned or unreadable: left.\n");
        failed++;
    } else if (prn & INST_PM_KEEP) {
        say("USB Printer Port (RDC) or rdcuprmn.dll is not this package's: left.\n");
    }
    /* 3. usbd.sys (design record 0024, section 9; question 687): the
     * recorded place, or, the record lost, SYSTEM32\DRIVERS and SYSTEM. */
    for (i = 0; i < 2; i++) {
        char at[W95_PATH];
        if (rec.Usbd) {
            if (i > 0) {
                break;
            }
            inst_copy(at, rec.UsbdPath, sizeof(at));
        } else if (byName) {
            join(at, sizeof(at), winDir, i == 0 ? "SYSTEM32\\DRIVERS" :
                 "SYSTEM");
            join(at, sizeof(at), at, W95_USBD_NAME);
        } else {
            break;
        }
        usbd_read(at, &now);
        if (now.State == 0) {
            if (rec.Usbd) {
                say("usbd.sys: not there any more\n");
            }
            continue;
        }
        if (now.State < 0 || (!byName && !file_hash(at, hash, NULL))) {
            say("usbd.sys could not be read (%s): left.\n", at);
            failed++;
            continue;
        }
        if (inst_w95_usbd_goes(rec.Usbd, rec.UsbdHash, byName ? "" : hash,
                               now.Ours)) {
            SetFileAttributesA(at, FILE_ATTRIBUTE_NORMAL);
            if (DeleteFileA(at)) {
                say("usbd.sys: removed (%s)\n", at);
                ops->Changed();
            } else {
                say("usbd.sys could not be removed (error %lu): delete %s "
                    "after the restart.\n", (unsigned long)GetLastError(),
                    at);
                steps++;
            }
        } else {
            say("usbd.sys: not removed, it is not this project's (%s)\n", at);
        }
    }
    /* The machine-wide setting values (task 19.4): each the record names,
     * by the settings table's literal names, the key left where it existed
     * before or still holds another value. */
    for (i = 0; i < instValueCount; i++) {
        if (instValues[i].Loc != INST_LOC_MW ||
            !inst_w95_rec_has_set(&rec, instValues[i].Name)) {
            continue;
        }
        if (!w95_set_delete(instValues[i].Name, NULL)) {
            failed++;
        }
    }
    if (inst_w95_rec_has_set(&rec, "RdcUsbCmNet") &&
        !w95_set_delete("RdcUsbCmNet", NULL)) failed++;
    /* 4. The record, once nothing it names is left to do, its two other
     * names (record_write's) first and its own last; kept otherwise for
     * the next uninstall. */
    join(dir, sizeof(dir), winDir, W95_REC_NAME);
    /* A receipt the monitor plan keeps keeps the record (record 0250). */
    if (failed == 0 && steps == 0 && (prn & INST_PM_FORGET)) {
        char names[3][W95_PATH];
        int n;
        record_paths(names[2], names[0], names[1]);
        for (n = 0; n < 3; n++) {
            if (file_state(names[n]) == 0) {
                continue;
            }
            SetFileAttributesA(names[n], FILE_ATTRIBUTE_NORMAL);
            if (DeleteFileA(names[n])) {
                ops->Changed();
            } else {
                say("%s could not be removed (error %lu): delete it after the "
                    "restart.\n", names[n], (unsigned long)GetLastError());
                steps++;
                break;
            }
        }
    } else {
        say("The record %s is kept for the next uninstall.\n", dir);
    }
    return inst_exit_code(0, failed, restart, steps);
}
