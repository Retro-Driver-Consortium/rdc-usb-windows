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
 * job on each ticked controller from the INF in the package's winwdm\
 * folder, so that SETUPX copies the image from beside it (question 1192);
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

#include "rdcu_inst_eng.h"
#include "rdcu_inst_una.h"
#include "rdcu_inst_w95w.h"
#include "rdcu_inst_safew.h"
#include "rdcu_inst_ext.h"

#define W95_PATH    MAX_PATH
#define W95_PAGE    "rdcupg.dll"

static const INST_W95_OPS *ops;

static int pfwPresent;
static int pfwMode;
static char root[W95_PATH];         /* the package root                     */
static char winDir[W95_PATH];       /* the Windows folder                   */
static char infSrc[W95_INFS][W95_PATH];    /* the three hosted controller INFs     */
static char infShort[W95_INFS][W95_PATH];  /* their 8.3 forms, for the helper      */
static const char *const infName[W95_INFS] = { W95_INF_XHCI, W95_INF_EHCI, W95_INF_CM };
static const char *const imgName[W95_INFS] = { "rdcuxhci.sys", "rdcuehci.sys", "rdcucm.sys" };
/* The class drivers of design record 0071, beside the controllers': the
 * HID minidriver rdcuhdu.sys with its class stand-in hidclass.sys, the
 * serial front end rdcuser.sys, the hosted miniport rdcunet.sys, and the storage front end's set rdcumscw.inf,
 * rdcumsio.inf, rdcumsc.sys and rdcumsio.pdr. Each class INF goes in
 * INF\OTHER, each image in SYSTEM32\DRIVERS, and the storage port driver
 * file in SYSTEM\IOSUBSYS, where the I/O Supervisor loads it for a unit's
 * child devnode; a file the class build did not make is not a fault, and
 * nothing of it is put in place. */
static char clsInfSrc[4][W95_PATH];
static char clsImgSrc[4][W95_PATH];
static char clsExtraSrc[W95_PATH];
static const char *const clsInfName[4] = { "rdcuhdu.inf", "rdcuserw.inf", "rdcunetw.inf", "rdcuprnw.inf" };
static const char *const clsImgName[4] = { "rdcuhdu.sys", "rdcuser.sys", "rdcunet.sys", "rdcuprn.sys" };
static const char *const clsExtraName = "hidclass.sys";
static int clsInfThere[4];      /* the INF and its image both carried      */
static char prnMonSrc[W95_PATH];
static int clsHid;              /* hidclass.sys carried                    */
/* The storage set of design record 0071, carried whole or not at all. */
static char mscInfSrc[2][W95_PATH];
static char mscImgSrc[W95_PATH];
static char mscPdrSrc[W95_PATH];
static const char *const mscInfName[2] = { "rdcumscw.inf", "rdcumsio.inf" };
static const char *const mscImgName = "rdcumsc.sys";
static const char *const mscPdrName = "rdcumsio.pdr";
static int mscThere;            /* the storage set carried                */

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
static int netChoice;
static int cmThere;
static char cmModels[65536]; /* the package INF, empty without a package */
/* The give-back at an update (design record 0061, section 6.1): each
 * controller's W95_GB_*, and whether rdcuxhcw.inf's and rdcuehcw.inf's
 * copies and images go in this run. */
static int gbAct[W95_MAX_CTLS];
static int gbInf[2];
static int gbAny;

static W95_REC rec;
static int extAvailable;
static int extSelected;
static char extSource[W95_PATH];
static char extInstance[INST_ID_CHARS];
static char extInf[2048];
static int recState;                /* uninstall: 1 read, 0 none, -1 bad   */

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
    DWORD n = (DWORD)cap - 1;
    LONG e;

    out[0] = '\0';
    e = RegQueryValueExA(k, name, NULL, &type, (LPBYTE)out, &n);
    if (e != ERROR_SUCCESS) {
        out[0] = '\0';
        return absent((DWORD)e) ? 0 : -1;
    }
    if (type != REG_SZ && type != REG_BINARY) {
        out[0] = '\0';
        return -1;
    }
    out[n < cap ? n : cap - 1] = '\0';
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
    /* The mark of WINUSB (inst_w95_wu_reg): the value whole, whatever the
     * image below is; a read that fails stops the run. */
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
        if (dot != NULL) {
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

/* The first two marks of WINUSB (question 1434), read by inst_w95_read
 * before scan; the third is read with the controllers. */
static int wuIni;
static int wuCfg;
static int wuOn;                /* the install's read, not the uninstall's */
static int wu_stop(int ini, int cfg, int reg);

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
        say("The configuration manager's list of devices could not be read "
            "(%ld): nothing is\nchanged.\n", (long)e);
        return 0;
    }
    for (i = 0;; i++) {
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
        ctls[nCtl++] = c;
    }
    RegCloseKey(parent);
    if (bad) {
        say("%d device entries could not be read: nothing is changed.\n",
            bad);
        return 0;
    }
    /* The third mark of WINUSB, before the helper is started or an INF
     * read: a controller's driver key (inst_w95_wu_regmark), with the
     * other two (question 1434). */
    if (wuOn) {
        int reg = 0;
        int k;

        for (k = 0; k < nCtl; k++) {
            int m = inst_w95_wu_regmark(ctls[k].Facts.HasDriver,
                                        ctls[k].Facts.KeyGone,
                                        ctls[k].DevLoader);
            if (m > 0 || (m < 0 && reg == 0)) {
                reg = m;
            }
        }
        if (!wu_stop(wuIni, wuCfg, reg)) {
            return 0;
        }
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
        c->Model = ops->Opts->Uninstall ? 0 :
                   inst_w95_inf_names((const char *)inf[k],
                                      inst_w95_inf_section(c->Facts.Type),
                                      c->Ids, c->IdsBytes);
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

/* The 95 files alone determine availability. An older NT-only package
 * has no audio95 payload. Read every file before offering the choice. */
static int audio_read(const char *folder)
{
    char dir[W95_PATH];
    int count = 0;
    int i;

    audioAvailable = audioSelected = 0;
    join(dir, sizeof(dir), folder, "audio95");
    for (i = 0; i < W95_AUDIO_FILES; i++) {
        int state;

        join(audioSrc[i], sizeof(audioSrc[i]), dir, audioName[i]);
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

/* The package's winwdm\ folder and its files; quiet (the uninstall, which
 * needs no package) says nothing of what is missing. 1 whole. */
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
            say("Cannot continue: Setup must run from the package's "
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
        join(infSrc[i], sizeof(infSrc[i]), dir, infName[i]);
        join(path, sizeof(path), dir, imgName[i]);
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
                say("Cannot continue: the package has no %s\\%s or %s\\%s. "
                    "Unzip the whole package.\n", W95_FOLDER, infName[i],
                    W95_FOLDER, imgName[i]);
            }
            return 0;
        }
        n = GetShortPathNameA(infSrc[i], infShort[i], sizeof(infShort[i]));
        if (n == 0 || n >= sizeof(infShort[i])) {
            if (!quiet) {
                say("Cannot continue: %s has no short form the helper can "
                    "read.\n", infSrc[i]);
            }
            return 0;
        }
    }
    join(pageSrc, sizeof(pageSrc), dir, W95_PAGE);
    if (file_state(pageSrc) != 1) {
        if (!quiet) {
            say("Cannot continue: the package has no %s\\%s. Unzip the "
                "whole package.\n", W95_FOLDER, W95_PAGE);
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
                say("%s could not be read as an INF: nothing is changed.\n",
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
    for (i = 0; i < 4; i++) {
        int verdict;

        join(clsInfSrc[i], sizeof(clsInfSrc[i]), dir, clsInfName[i]);
        join(clsImgSrc[i], sizeof(clsImgSrc[i]), dir, clsImgName[i]);
        verdict = inst_w95_class_pair(file_state(clsInfSrc[i]),
                                      file_state(clsImgSrc[i]));
        if (verdict == W95_CLS_PARTIAL) {
            if (!quiet) {
                say("Cannot continue: the package has one of %s\\%s and "
                    "%s\\%s but not the other, or one could not be read. "
                    "Unzip the whole package.\n", W95_FOLDER, clsInfName[i],
                    W95_FOLDER, clsImgName[i]);
            }
            return 0;
        }
        clsInfThere[i] = verdict == W95_CLS_CARRY;
        note("w95: class %s: %s\n", clsInfName[i],
             clsInfThere[i] ? "carried" : "not carried");
    }
    join(prnMonSrc, sizeof(prnMonSrc), dir, "rdcuprmn.dll");
    if (inst_w95_prn_set(file_state(clsInfSrc[3]),
                          file_state(clsImgSrc[3]), file_state(prnMonSrc)) ==
        W95_CLS_PARTIAL) {
        if (!quiet) say("The printer set is incomplete or unreadable.\n");
        return 0;
    }
    join(clsExtraSrc, sizeof(clsExtraSrc), dir, clsExtraName);
    clsHid = file_state(clsExtraSrc) == 1;
    if (!inst_w95_hid_extra(clsInfThere[0] ? W95_CLS_CARRY : W95_CLS_NONE,
                            clsHid)) {
        if (!quiet) {
            say("Cannot continue: the package has the HID minidriver but no "
                "%s\\%s. Unzip the whole package.\n", W95_FOLDER, clsExtraName);
        }
        return 0;
    }
    /* The storage set (design record 0071): its two INFs, its image and its
     * port driver file, all four or none - a part the class build did not
     * make leaves the set out, but some of the four alone, or one that could
     * not be read, is a package fault that stops the run before any change. */
    for (i = 0; i < 2; i++) {
        join(mscInfSrc[i], sizeof(mscInfSrc[i]), dir, mscInfName[i]);
    }
    join(mscImgSrc, sizeof(mscImgSrc), dir, mscImgName);
    join(mscPdrSrc, sizeof(mscPdrSrc), dir, mscPdrName);
    {
        int m = inst_w95_msc_set(file_state(mscInfSrc[0]),
                                 file_state(mscInfSrc[1]),
                                 file_state(mscImgSrc),
                                 file_state(mscPdrSrc));
        if (m == W95_CLS_PARTIAL) {
            if (!quiet) {
                say("Cannot continue: the package has some but not all of "
                    "%s\\%s, %s\\%s, %s\\%s and %s\\%s, or one could not be "
                    "read. Unzip the whole package.\n", W95_FOLDER, mscInfName[0],
                    W95_FOLDER, mscInfName[1], W95_FOLDER, mscImgName,
                    W95_FOLDER, mscPdrName);
            }
            return 0;
        }
        mscThere = m == W95_CLS_CARRY;
        note("w95: storage set: %s\n", mscThere ? "carried" : "not carried");
    }
    join(usbdSrc, sizeof(usbdSrc), dir, W95_USBD_SRC);
    if (file_state(usbdSrc) != 1) {
        if (!quiet) {
            say("Cannot continue: the package has no %s\\%s. Unzip the "
                "whole package.\n", W95_FOLDER, W95_USBD_SRC);
        }
        return 0;
    }
    return 1;
}

/* The record's SUM lines are full and this update's file would not fit: the
 * run stops before any change (package_sums runs before a file is put)
 * rather than forget a file it still owns (design record 0071, section 8). */
static int record_full(void)
{
    say("Cannot continue: the install's record cannot hold every file of "
        "this update beside the older copies still installed. Nothing has "
        "been changed; uninstall this package first, then run Setup again.\n");
    return 0;
}

/* The companions share an INF. The xHCI box still decides whether a
 * companion install also needs the xHCI INF (question 1873). */
static int w95_skip_xhci_inf(void)
{
    return (first[STK_T_UHCI] || first[STK_T_OHCI] || first[STK_T_EHCI]) &&
           !first[STK_T_XHCI];
}

/* The package's INFs and images by their SHA-256 added to rec's SUM lines
 * (inst_w95_rec_sum, which keeps an earlier install's entry of a name
 * beside this run's). 1 every one read and held. */
static int package_sums(int skipXhci)
{
    char img[W95_PATH];
    char hash[65];
    int i;

    for (i = 0; i < W95_INFS; i++) {
        if ((i == 0 && skipXhci) || (i == 2 && !cmInclude)) {
            continue;
        }
        join(img, sizeof(img), root, W95_FOLDER);
        join(img, sizeof(img), img, imgName[i]);
        if (!file_hash(infSrc[i], hash, NULL)) {
            say("%s could not be read: nothing is changed.\n", infSrc[i]);
            return 0;
        }
        if (!inst_w95_rec_sum(&rec, infName[i], hash)) {
            return record_full();
        }
        if (!file_hash(img, hash, NULL)) {
            say("%s could not be read: nothing is changed.\n", img);
            return 0;
        }
        if (!inst_w95_rec_sum(&rec, imgName[i], hash)) {
            return record_full();
        }
    }
    /* The controllers' CopyFiles places this beside the system DLLs. */
    if (!file_hash(pageSrc, hash, NULL)) {
        say("%s could not be read: nothing is changed.\n", pageSrc);
        return 0;
    }
    if (!inst_w95_rec_sum(&rec, W95_PAGE, hash)) {
        return record_full();
    }
    /* The class drivers' INFs and images, by their bytes too, so that the
     * uninstall takes away the copies SETUPX makes of them (design record
     * 0071); a part not carried adds nothing. */
    for (i = 0; i < 4; i++) {
        if (!clsInfThere[i] || (i == 2 && (!netChoice || !cmInclude))) {
            continue;
        }
        if (!file_hash(clsInfSrc[i], hash, NULL)) {
            say("%s could not be read: nothing is changed.\n", clsInfSrc[i]);
            return 0;
        }
        if (!inst_w95_rec_sum(&rec, clsInfName[i], hash)) {
            return record_full();
        }
        if (!file_hash(clsImgSrc[i], hash, NULL)) {
            say("%s could not be read: nothing is changed.\n", clsImgSrc[i]);
            return 0;
        }
        if (!inst_w95_rec_sum(&rec, clsImgName[i], hash)) {
            return record_full();
        }
    }
    if (clsInfThere[3]) {
        if (!file_hash(prnMonSrc, hash, NULL) ||
            !inst_w95_rec_sum(&rec, "rdcuprmn.dll", hash)) return 0;
    }
    if (clsInfThere[0] && clsHid) {
        if (!file_hash(clsExtraSrc, hash, NULL)) {
            say("%s could not be read: nothing is changed.\n", clsExtraSrc);
            return 0;
        }
        if (!inst_w95_rec_sum(&rec, clsExtraName, hash)) {
            return record_full();
        }
    }
    /* The storage set's files, by their bytes too (design record 0071), so
     * that the uninstall takes away the INFs' copies, the image and the
     * port driver file. */
    if (mscThere) {
        for (i = 0; i < 2; i++) {
            if (!file_hash(mscInfSrc[i], hash, NULL)) {
                say("%s could not be read: nothing is changed.\n", mscInfSrc[i]);
                return 0;
            }
            if (!inst_w95_rec_sum(&rec, mscInfName[i], hash)) {
                return record_full();
            }
        }
        if (!file_hash(mscImgSrc, hash, NULL)) {
            say("%s could not be read: nothing is changed.\n", mscImgSrc);
            return 0;
        }
        if (!inst_w95_rec_sum(&rec, mscImgName, hash)) {
            return record_full();
        }
        if (!file_hash(mscPdrSrc, hash, NULL)) {
            say("%s could not be read: nothing is changed.\n", mscPdrSrc);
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

    if (_stricmp(name, "rdcuprmn.dll") == 0 || _stricmp(name, "rdcupg.dll") == 0) {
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
 * at the name's install place, or, for an INF, a copy SETUPX made under
 * another name in INF\OTHER or INF, the folders the uninstall and the
 * give-back list. A hash held nowhere is retired, so the record does not
 * grow with each update and still names every copy the uninstall is to take
 * away. A hash is retired only on positive evidence of absence: a file that
 * could not be read, or a folder of copies that could not be listed to its
 * end, keeps every hash of the name (inst_w95_rec_sum_keep). */
static void sums_prune(void)
{
    char dir[W95_PATH];
    char path[W95_PATH];
    char hash[65];
    char atHash[65];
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
        int isInf;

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
                              listed, copy, copyCount);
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
            {
                const W95_INF_NEW *nw = inf_new(name);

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

/* One text file's mark (design record 0061, section 5): rule's answer, 1 or
 * 0; -1 where it could not be read. A file that is not there is 0 where
 * missingOk (CONFIG.SYS, which a system may have none of) and -1 otherwise
 * (SYSTEM.INI of a Windows folder). */
static int wu_file_mark(const char *path, int missingOk,
                        int (*rule)(const char *, size_t))
{
    unsigned char *b;
    DWORD n;
    int s = file_state(path);
    int r;

    if (s == 0) {
        return missingOk ? 0 : -1;
    }
    if (s < 0) {
        return -1;
    }
    b = file_bytes(path, &n);
    if (b == NULL) {
        return -1;
    }
    r = rule((const char *)b, (size_t)n);
    free(b);
    return r;
}

/* WINUSB's marks in SYSTEM.INI and CONFIG.SYS (each 1, 0 or -1 not read).
 * The boot drive's CONFIG.SYS is taken to be the Windows drive's, and C:\'s
 * as well where that is another drive. */
static void wu_files(int *ini, int *cfg)
{
    char path[W95_PATH];
    int c2;

    join(path, sizeof(path), winDir, "SYSTEM.INI");
    *ini = wu_file_mark(path, 0, inst_w95_wu_ini);
    note("w95: WINUSB: %s: mark %d\n", path, *ini);
    path[0] = winDir[0];
    path[1] = ':';
    path[2] = '\\';
    path[3] = '\0';
    join(path, sizeof(path), path, "CONFIG.SYS");
    *cfg = wu_file_mark(path, 1, inst_w95_wu_cfg);
    note("w95: WINUSB: %s: mark %d\n", path, *cfg);
    if (_strnicmp(path, "C:\\", 3) != 0) {
        c2 = wu_file_mark("C:\\CONFIG.SYS", 1, inst_w95_wu_cfg);
        note("w95: WINUSB: C:\\CONFIG.SYS: mark %d\n", c2);
        if (c2 > 0 || (c2 < 0 && *cfg <= 0)) {
            *cfg = c2;
        }
    }
}

/* Stops the run, before any change, where WINUSB is installed or a mark
 * could not be read (question 1434). 1 go on; 0 said. reg: the
 * controllers' mark, 0 while they are not read yet. */
static int wu_stop(int ini, int cfg, int reg)
{
    char text[1024];
    int v = inst_w95_winusb(ini, cfg, reg);

    note("w95: WINUSB: verdict %d (SYSTEM.INI %d, CONFIG.SYS %d, driver "
         "keys %d)\n", v, ini, cfg, reg);
    if (v == W95_WU_ABSENT) {
        return 1;
    }
    inst_w95_winusb_text(v, ini, cfg, reg, text, sizeof(text));
    say("%s", text);
    return 0;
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
            say("Cannot continue: /set %s=%lu does not apply on Windows 95.\n"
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
        say("Cannot continue: the Windows folder could not be read.\n");
        return INST_EXIT_REFUSED;
    }
    if (o->Dir[0] != '\0') {
        note("w95: /dir %s is not used: the route reads %s\\\n", o->Dir,
             W95_FOLDER);
    }
    if (!o->Uninstall) {
        if (!package_read(0)) {
            return INST_EXIT_REFUSED;
        }
        join(path, sizeof(path), root, W95_FOLDER);
        if (!audio_read(path)) {
            say("The USB audio and MIDI set is incomplete or unreadable.\n");
            return INST_EXIT_REFUSED;
        }
        if (o->Audio && !audioAvailable) {
            say("/audio: this package has no hosted USB audio and MIDI set.\n");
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
        say("%s", text);
        return INST_EXIT_REFUSED;
    }
    /* Question 1434: WINUSB, by SYSTEM.INI and CONFIG.SYS here and by the
     * controllers' driver keys once they are read below; a mark found, or
     * a read that failed, stops the run before any change. */
    wu_files(&wuIni, &wuCfg);
    if (!wu_stop(wuIni, wuCfg, 0)) {
        return INST_EXIT_REFUSED;
    }
    /* usbd.sys (design record 0024, section 8), decided once. */
    usbd_read(usbdSrc, &pkg);
    if (!pkg.VersionRead || !pkg.Ours) {
        say("Cannot continue: the package's %s\\%s is not this project's "
            "usbd.sys (its version\nresource could not be read as "
            "such).\n", W95_FOLDER, W95_USBD_SRC);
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
    wuOn = 1;
    v = scan();
    wuOn = 0;
    if (!v) {
        return INST_EXIT_REFUSED;
    }
    return -1;
}

/* ---- the plan ------------------------------------------------------------------------ */

static int record_read(int take);

/* The driver key SETUPX bound to an owned connection-manager devnode. */
static int net_key(const W95_CTL *c, REGSAM access, HKEY *key)
{
    char path[INST_DRIVER_PATH_CHARS];
    char driver[INST_DRIVER_BYTES];
    HKEY node;
    LONG e;
    join(path, sizeof(path), "Enum", c->Id);
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &node);
    if (e != ERROR_SUCCESS) return 0;
    e = w95_reg_text(node, "Driver", driver, sizeof(driver));
    RegCloseKey(node);
    if (e <= 0 || !inst_driver_key_path(path, sizeof(path), 0, driver)) return 0;
    return RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, access, key) == ERROR_SUCCESS;
}

static int net_read(void)
{
    int i;
    int value = 0;
    int seen = 0;
    for (i = 0; i < nCtl; i++) {
        HKEY k;
        DWORD v = 0, type = 0, bytes = 4;
        LONG e;
        if (ctls[i].Ctrl.Type != W95_T_CM ||
            ctls[i].Ctrl.Owner != STK_O_OURS) continue;
        if (!net_key(&ctls[i], KEY_READ, &k)) return -1;
        e = RegQueryValueExA(k, "RdcUsbCmNet", NULL, &type, (BYTE *)&v, &bytes);
        RegCloseKey(k);
        if (!absent(e) && (e != ERROR_SUCCESS || bytes != 4 ||
            (type != REG_BINARY && type != REG_DWORD))) return -1;
        if (e == ERROR_SUCCESS) {
            seen = 1;
            if (v == 1) value = 1;
        }
    }
    {
        HKEY k;
        LONG e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, INST_MW_KEY, 0, KEY_READ, &k);
        if (e == ERROR_SUCCESS) {
            DWORD v = 0, type = 0, bytes = 4;
            e = RegQueryValueExA(k, "RdcUsbCmNet", NULL, &type, (BYTE *)&v, &bytes);
            RegCloseKey(k);
            if (e == ERROR_SUCCESS) {
                if (bytes != 4 || (type != REG_BINARY && type != REG_DWORD)) return -1;
                return v == 1;
            }
        }
        if (e != ERROR_SUCCESS && !absent(e)) return -1;
    }
    return seen ? value : rec.NetSet ? rec.Net : 0;
}

static int w95_read_back(HKEY k, const char *name, DWORD type,
                          const void *data, DWORD size);

static int record_write(void);

static int net_write(void)
{
    int i;
    int ok = 1;
    int wrote = 0;
    DWORD v = netChoice ? 1 : 0;
    for (i = 0; i < nCtl; i++) {
        HKEY k;
        W95_CTL c;
        int classOnly;
        if (ctls[i].Ctrl.Type != W95_T_CM) continue;
        c = ctls[i];
        if (ctl_read(&c, &classOnly) <= 0) { ok = 0; continue; }
        if (!inst_eq(c.Service, "rdcucm")) continue;
        if (!inst_w95_rec_ctl(&rec, c.Id) || !record_write()) return 0;
        if (!net_key(&c, KEY_SET_VALUE | KEY_QUERY_VALUE, &k)) {
            ok = 0;
            continue;
        }
        if (RegSetValueExA(k, "RdcUsbCmNet", 0, REG_BINARY, (BYTE *)&v, 4) !=
                ERROR_SUCCESS || !w95_read_back(k, "RdcUsbCmNet", REG_BINARY, &v, 4)) {
            ok = 0;
        } else {
            wrote++;
            ops->Changed();
        }
        RegCloseKey(k);
    }
    {
        HKEY k;
        LONG e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, INST_MW_KEY, 0,
                               KEY_QUERY_VALUE | KEY_SET_VALUE, &k);
        if (absent(e) && wrote == 0 &&
            (ops->Opts->NoTbNet || (cmInclude && netChoice))) {
            e = RegCreateKeyExA(HKEY_LOCAL_MACHINE, INST_MW_KEY, 0, NULL,
                REG_OPTION_NON_VOLATILE, KEY_QUERY_VALUE | KEY_SET_VALUE,
                NULL, &k, NULL);
        }
        if (e == ERROR_SUCCESS) {
            DWORD type = 0, bytes = 0;
            e = RegQueryValueExA(k, "RdcUsbCmNet", NULL, &type, NULL, &bytes);
            if (e == ERROR_SUCCESS || (absent(e) && wrote == 0 &&
                (ops->Opts->NoTbNet || (cmInclude && netChoice)))) {
                if (!inst_w95_rec_set(&rec, "RdcUsbCmNet") || !record_write() ||
                    RegSetValueExA(k, "RdcUsbCmNet", 0, REG_DWORD, (BYTE *)&v, 4) !=
                    ERROR_SUCCESS || !w95_read_back(k, "RdcUsbCmNet", REG_DWORD, &v, 4)) ok = 0;
                else ops->Changed();
            } else if (!absent(e)) ok = 0;
            RegCloseKey(k);
        } else if (!absent(e)) ok = 0;
    }
    return ok;
}

/* The Windows 95 route offers only the direct-interface image audited in
 * record 0083. It never substitutes the unsupported FTDI bus binding. */
static int external_available(void)
{
    char hash[65];
    DWORD attributes;
    extSelected = 0;
    join(extSource, sizeof(extSource), root, INST_EXT_DIR);
    attributes = GetFileAttributesA(extSource);
    if (inst_ext_carried((unsigned long)attributes, GetLastError()) !=
        INST_EXT_FOLDER) { extAvailable = 0; return 0; }
    join(extSource, sizeof(extSource), extSource, instExtOld[0].Rel);
    extAvailable = file_hash(extSource, hash, NULL) &&
                   inst_ext_old_allowed(0, 0, hash);
    if (extAvailable) say("  [ ] libusb0 (external; select an unbound USB instance)\n");
    return extAvailable;
}

static int external_pick(void)
{
    char answer[16];
    char id[22];
    char path[W95_PATH];
    static W95_CTL c;
    int classOnly;

    extSelected = 0;
    if (!extAvailable || ops->Opts->Yes) return 1;
    if (!ops->Ask(INST_Q_OTHER, "External driver: 1 libusb0, Enter none: ",
                  answer, sizeof(answer))) return 0;
    if (answer[0] == '\0') return 1;
    if (inst_ext_old_pick(answer, 0) != 0) {
        say("External driver skipped: invalid or unavailable choice; continuing the install.\n");
        return 1;
    }
    if (!ops->Ask(INST_Q_OTHER,
        "USB instance (USB\\VID_hhhh&PID_hhhh\\instance, capitals): ",
        extInstance, sizeof(extInstance))) return 0;
    if (!inst_ext_old_instance(extInstance, id, sizeof(id))) {
        say("External driver skipped: invalid USB instance; continuing the install.\n");
        return 1;
    }
    memset(&c, 0, sizeof(c));
    inst_copy(c.Id, extInstance, sizeof(c.Id));
    if (ctl_read(&c, &classOnly) != 1 || c.Facts.HasDriver) {
        say("External driver skipped: instance absent, unreadable or already bound; left alone. Continuing the install.\n");
        return 1;
    }
    join(path, sizeof(path), winDir, "SYSTEM32\\DRIVERS\\libusb0.sys");
    if (file_state(path) != 0) {
        say("External driver skipped: destination image unavailable; left alone. Continuing the install.\n");
        return 1;
    }
    join(path, sizeof(path), winDir, "INF\\OTHER\\rdculib.inf");
    if (file_state(path) != 0) {
        say("External driver skipped: destination INF unavailable; left alone. Continuing the install.\n");
        return 1;
    }
    if (!inst_ext_old_inf(id, extInf, sizeof(extInf))) return 0;
    extSelected = 1;
    say("  libusb0: %s, through *WDMKIT.\n", extInstance);
    return 1;
}

static void pfw_plan(void)
{
    if (pfwMode == INST_VSD_SELECTED) {
        say("  [x] Find controllers and devices above 4 GB (RDCUPFW.VXD)\n");
    } else if (pfwMode == INST_VSD_DESELECTED) {
        say("  [ ] Find controllers and devices above 4 GB (RDCUPFW.VXD)\n");
    }
}

static void no_work(void)
{
    say("No controller is to be installed: nothing is changed. (The "
        "controller switches\n/uhci, /ohci, /ehci and /xhci tick a "
        "box.)\n");
}

int inst_w95_plan_out(void)
{
    const INST_OPTS *o = ops->Opts;
    const char *refusal;
    char label[128];
    int t;
    int i;

    if (o->Uninstall) {
        return -1;
    }
    external_available();
    planned = inst_w95_plan(ctls, nCtl, o->StkTick, o->StkUntick, box,
                            first, &refusal);
    (void)inst_w95_cm_plan(ctls, nCtl, 0, &cmBox);
    cmInclude = inst_tb_box_default(cmThere, cmBox.Count != 0, o->Thunderbolt,
                                    cmBox.Other != 0, cmBox.Ours != 0);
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
        if (record_read(0) > 0) {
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
    netChoice = net_read();
    if (netChoice < 0) {
        say("RdcUsbCmNet could not be read. Nothing has been changed.\n");
        return INST_EXIT_REFUSED;
    }
    if (o->TbNet && (!cmThere || !clsInfThere[2])) {
        say("/tbnet: this package has no Thunderbolt networking driver for "
            "this system\n");
        return INST_EXIT_REFUSED;
    }
    netChoice = o->TbNet ? 1 : o->NoTbNet ? 0 : netChoice;
    say("  [%c] Thunderbolt networking\n", netChoice ? 'x' : ' ');
    say("USB host controllers (Windows 95, under rdc-winwdm):\n");
    for (t = 0; t < STK_TYPES; t++) {
        if (box[t].State == STK_B_NONE) {
            continue;
        }
        inst_stk_label(&box[t], label, sizeof(label));
        say("  [%c] %s: %s\n", first[t] ? 'x' : ' ',
            inst_stk_type_name(t), label);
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
    pfwMode = inst_pfw_mode(INST_PFW_SYS_9X, 0, pfwPresent, cmInclude,
                            !o->NoPfw);
    pfw_plan();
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
    for (i = 0; i < 4; i++) {
        if (clsInfThere[i] && (i != 2 || (netChoice && cmInclude))) {
            say("The class driver %s and %s: put in %s\\INF\\OTHER and "
                "%s\\SYSTEM32\\DRIVERS\n", clsInfName[i], clsImgName[i],
                winDir, winDir);
        }
    }
    if (clsInfThere[0] && clsHid) {
        say("%s: put in %s\\SYSTEM32\\DRIVERS\n", clsExtraName, winDir);
    }
    if (clsInfThere[3]) {
        say("rdcuprmn.dll: put in %s\\SYSTEM and register USB Printer Port (RDC)\n", winDir);
    }
    if (mscThere) {
        say("The storage set %s and %s: put in %s\\INF\\OTHER; %s in "
            "%s\\SYSTEM32\\DRIVERS; %s in %s\\SYSTEM\\IOSUBSYS\n",
            mscInfName[0], mscInfName[1], winDir, mscImgName, winDir,
            mscPdrName, winDir);
    }
    if (audioAvailable) {
        say("  [%c] Class: USB audio and MIDI (/audio or /noaudio)\n",
            audioSelected ? 'x' : ' ');
        say("  USB audio and MIDI use rdc-winwdm's Windows 95 WinMM driver.\n"
            "  See the kit's hosted WinMM instructions for availability.\n");
        if (audioSelected) {
            say("  %s and %s: put in %s\\SYSTEM32\\DRIVERS\n"
                "  %s and %s: put in %s\\INF\\OTHER\n",
                audioName[0], audioName[1], winDir, audioName[2], audioName[3],
                winDir);
        }
    }
    {
        /* rdc-winwdm's WPA supplicant, whether it is installed (design
         * record 0069): the line the plan shows, nothing installed. */
        const char *w = inst_eng_wpa_plan();

        if (w != NULL) {
            say("%s\n", w);
        }
    }
    say("\n");
    if (refusal != NULL) {
        say("Cannot continue: %s\n", refusal);
        return INST_EXIT_REFUSED;
    }
    if ((o->List || o->Yes || o->Thunderbolt) && o->Pfw &&
        (!cmInclude || !pfwPresent)) {
        say("RDCUPFW is part of the Thunderbolt / USB4 support.\n");
        return INST_EXIT_REFUSED;
    }
    if (o->List) {
        say("(/list: nothing will be changed.)\n");
        return INST_EXIT_DONE;
    }
    if (planned == 0 && !extAvailable && !audioSelected &&
        !(audioAvailable && !o->Yes && !o->NoAudio) &&
        !gbAny && !o->NoTbNet && !o->TbNet && !(cmThere && cmBox.Count) &&
        pfwMode == INST_VSD_INACTIVE && !o->Pfw) {
        no_work();
        return INST_EXIT_DONE;
    }
    return -1;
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
            o->Thunderbolt, 0, cmBox.Other != 0, 0, cmBox.Ours != 0,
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
    if (ops->Opts->Pfw && (!cmInclude || !pfwPresent)) {
        say("RDCUPFW is part of the Thunderbolt / USB4 support.\n");
        return INST_EXIT_REFUSED;
    }
    {
        int mode = inst_pfw_mode(INST_PFW_SYS_9X, 0, pfwPresent, cmInclude,
                                 !ops->Opts->NoPfw);

        if (pfwMode != mode) {
            pfwMode = mode;
            pfw_plan();
        }
    }
    if (cmInclude && clsInfThere[2] && !ops->Opts->Yes &&
        !ops->Opts->TbNet && !ops->Opts->NoTbNet) {
        char text[1024];
        char line[16];
        int answer;
        inst_yesno_question(text, sizeof(text), "Install Thunderbolt networking?",
                            "turn it on", "leave it off", netChoice);
        do {
            if (!ops->Ask(INST_Q_TBNET, text, line, sizeof(line)))
                return INST_EXIT_REFUSED;
            answer = inst_tb_answer(line, netChoice);
        } while (answer < 0);
        netChoice = answer;
    }
    planned = 0;
    {
        int i;
        for (i = 0; i < nCtl; i++) {
            planned += ctls[i].Install;
        }
    }
    if (!audio_ask() || !external_pick()) return INST_EXIT_REFUSED;
    if (planned == 0 && !extSelected && !audioSelected &&
        !gbAny && !ops->Opts->NoTbNet &&
        !ops->Opts->TbNet && pfwMode != INST_VSD_SELECTED &&
        pfwMode != INST_VSD_DESELECTED) {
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
    DeleteFileA(tmp);
    if (!CopyFileA(from, tmp, FALSE)) {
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
static int record_read(int take)
{
    char path[W95_PATH];
    char tmp[W95_PATH];
    char bak[W95_PATH];
    int r;

    record_paths(path, tmp, bak);
    r = record_read_at(path);
    if (r != 0) {
        return r;
    }
    if (record_read_at(tmp) > 0) {
        if (!take) {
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

static int record_failed(void)
{
    say("The install's record %s\\%s could not be written: nothing further "
        "is changed.\n", winDir, W95_REC_NAME);
    return INST_EXIT_FAILED;
}

static void remove_copies(const char *dir, const char *pattern, int byName,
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
            verdict = ops->HelperJob(INST_DI_REMOVE, c.Id, "", NULL, 0, 0,
                                     detail, sizeof(detail));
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
        if (RegQueryValueExA(key, "Driver", NULL, &type, (BYTE *)text, &size) ==
            ERROR_FILE_NOT_FOUND) *driver = 2;
    }
    RegCloseKey(key);
    return 1;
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
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    DWORD code = 1;
    int ok;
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
    join(exe, sizeof(exe), winDir, "RUNDLL32.EXE");
    sum_path("rdcuprmn.dll", dll, sizeof(dll));
    _snprintf(cmd, sizeof(cmd), "\"%s\" \"%s\",InstallMonitor", exe, dll);
    cmd[sizeof(cmd) - 1] = '\0';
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

/* Delete the owned registration before its DLL: a failed key deletion
 * leaves the DLL and its recorded bytes for a later uninstall. */
static int prn_unregister(void)
{
    int driver;
    int key = prn_key(&driver);
    char path[W95_PATH];
    char bak[W95_PATH];
    sum_path("rdcuprmn.dll", path, sizeof(path));
    inst_copy(bak, path, sizeof(bak));
    strcpy(strrchr(bak, '.'), ".RD~");
    if (file_state(path) == 0 && file_state(bak) != 0) {
        if (!prn_owned() || !MoveFileA(bak, path)) return 0;
        ops->Changed();
    }
    if (key == 0) return 1;
    if (!prn_owned()) return 0;
    if (RegDeleteKeyA(HKEY_LOCAL_MACHINE, W95_PRN_KEY) != ERROR_SUCCESS) return 0;
    ops->Changed();
    return 1;
}

static int w95_set_delete(const char *name);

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

/* One recorded /set value's deletion: 1 deleted, 0 the deletion failed. */
static int w95_del_cb(void *ctx, const char *name)
{
    (void)ctx;
    return w95_set_delete(name);
}

/* /defaults (task 19.4): each recorded machine-wide /set value deleted
 * from Services\RdcUsb, its SET line dropped on success, so a later run or
 * uninstall does not bring the value back; a value whose deletion fails
 * keeps its line, and the run reports the failure. 1 all gone (or none
 * recorded), 0 said. */
static int set_defaults_clear(void)
{
    int net = inst_w95_rec_has_set(&rec, "RdcUsbCmNet");
    int ok;
    /* Networking has its own choice, independent of /defaults. */
    if (net) inst_w95_rec_unset(&rec, "RdcUsbCmNet");
    ok = inst_w95_rec_defaults(&rec, w95_del_cb, NULL);
    if (net && !inst_w95_rec_set(&rec, "RdcUsbCmNet")) ok = 0;
    return ok;
}

static int external_unbound(void)
{
    static W95_CTL c;
    int classOnly;
    memset(&c, 0, sizeof(c));
    inst_copy(c.Id, extInstance, sizeof(c.Id));
    return ctl_read(&c, &classOnly) == 1 && !c.Facts.HasDriver;
}

static int external_install(void)
{
    char hash[65];
    char path[W95_PATH];
    char infPath[W95_PATH];
    char shortInf[W95_PATH];
    char detail[256];
    HANDLE h;
    DWORD n;
    DWORD wrote;
    int verdict;
    int ok;

    if (!extSelected) return 1;
    if (!external_unbound() || !file_hash(extSource, hash, NULL) ||
        !inst_ext_old_allowed(0, 0, hash)) return 0;
    join(path, sizeof(path), winDir, "SYSTEM32\\DRIVERS\\libusb0.sys");
    join(infPath, sizeof(infPath), winDir, "INF\\OTHER\\rdculib.inf");
    if (file_state(path) != 0 || file_state(infPath) != 0 || !ops->HelperReady()) return 0;
    if (!inst_w95_rec_sum(&rec, "libusb0.sys", hash)) return 0;
    n = (DWORD)strlen(extInf);
    inst_sha256((const unsigned char *)extInf, (size_t)n, hash);
    if (!inst_w95_rec_sum(&rec, "rdculib.inf", hash) ||
        !inst_w95_rec_ctl(&rec, extInstance) || !record_write()) return 0;
    if (!put_file(extSource, path) || !file_hash(path, hash, NULL) ||
        !inst_ext_old_allowed(0, 0, hash)) return 0;
    ops->Changed();
    h = CreateFileA(infPath, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    wrote = 0;
    ok = WriteFile(h, extInf, n, &wrote, NULL) && wrote == n && FlushFileBuffers(h);
    if (!CloseHandle(h)) ok = 0;
    if (!ok) {
        DeleteFileA(infPath);
        return 0;
    }
    if (!file_hash(infPath, hash, NULL) ||
        !inst_w95_rec_ours_as(&rec, "rdculib.inf", hash) ||
        !GetShortPathNameA(infPath, shortInf, sizeof(shortInf))) return 0;
    detail[0] = '\0';
    if (!external_unbound()) return 0;
    verdict = ops->HelperJob(INST_DI_INSTALL, extInstance, "libusb-win32",
                             shortInf, 0, 1, detail, sizeof(detail));
    say("  %s%s%s\n", inst_di_verdict_text(verdict), detail[0] ? ": " : "", detail);
    return verdict == INST_DI_V_INSTALLED || verdict == INST_DI_V_INSTALLED_RESTART;
}

/* A filename and its recovery files may be replaced only when absent or
 * owned by an earlier run. Check before recording the new package hashes. */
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

int inst_w95_run(void)
{
    char dir[W95_PATH];
    char to[W95_PATH];
    char hash[65];
    char detail[256];
    int done[W95_INFS];
    int failed = 0;
    int restart = 0;
    int steps = 0;
    int verdict;
    int allOk = 1;
    int i;
    int k;
    DWORD size;

    nInfNew = 0;
    /* What an earlier install recorded is kept: its controllers, and its
     * files' hashes until this run's replace them name by name. */
    if (record_read(1) < 0) {
        say("The record of an earlier install, %s\\%s, could not be read: "
            "nothing is changed.\nRun the uninstall first, which finds what "
            "was installed by its names.\n", winDir, W95_REC_NAME);
        return INST_EXIT_REFUSED;
    }
    if (clsInfThere[3] && !prn_owned()) {
        say("The printer monitor is unowned or unreadable: nothing is changed.\n");
        return INST_EXIT_REFUSED;
    }
    if (clsInfThere[3]) rec.Printer = 1;
    rec.NetSet = 1;
    rec.Net = netChoice;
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
    if (!package_sums(w95_skip_xhci_inf())) {
        return INST_EXIT_FAILED;
    }
    if (!record_write()) {
        return record_failed();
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
    for (i = 0; i < 4; i++) {
        if (!clsInfThere[i] || (i == 2 && (!netChoice || !cmInclude))) {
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
     * drivers', so that a unit's child devnode is matched from rdcumsio.inf
     * when it appears. */
    for (i = 0; i < 2; i++) {
        if (!mscThere) {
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
    for (i = 0; i < 4; i++) {
        if (!clsInfThere[i] || (i == 2 && (!netChoice || !cmInclude))) {
            continue;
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
    if (clsInfThere[3]) {
        const W95_INF_NEW *nw = inf_new("rdcuprnw.inf");
        char hash[65];
        char pkgHash[65];
        char img[W95_PATH];
        int ok = nw != NULL && nw->ok;
        sum_path("rdcuprn.sys", img, sizeof(img));
        ok = ok && file_hash(img, hash, NULL) &&
             file_hash(clsImgSrc[3], pkgHash, NULL) &&
             _stricmp(hash, pkgHash) == 0;
        sum_path("rdcuprmn.dll", to, sizeof(to));
        if (!ok || !put_file(prnMonSrc, to) ||
            !file_hash(to, hash, NULL) || !file_hash(prnMonSrc, pkgHash, NULL) ||
            _stricmp(hash, pkgHash) != 0 || !prn_register()) {
            say("The printer monitor could not be installed whole.\n");
            failed++;
        }
    }
    if (clsInfThere[0] && clsHid) {
        join(to, sizeof(to), dir, clsExtraName);
        if (put_file(clsExtraSrc, to)) {
            say("%s: put in %s\n", clsExtraName, dir);
            ops->Changed();
        } else {
            say("%s could not be put in %s (error %lu).\n", clsExtraName,
                dir, (unsigned long)GetLastError());
            failed++;
        }
    }
    if (mscThere) {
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
        join(src, sizeof(src), root, W95_FOLDER);
        join(src, sizeof(src), src, imgName[2]);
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
        verdict = ops->HelperJob(INST_DI_INSTALL, ctls[i].Id, ctls[i].Desc,
                                 infShort[k], ops->Opts->Force,
                                 inst_w95_nocopy(ctls[i].Ctrl.Type, done),
                                 detail, sizeof(detail));
        say("  %s%s%s\n", inst_di_verdict_text(verdict),
            detail[0] ? ": " : "", detail);
        inst_w95_done(ctls[i].Ctrl.Type, verdict == INST_DI_V_INSTALLED ||
                      verdict == INST_DI_V_INSTALLED_RESTART, done);
        if (verdict == INST_DI_V_INSTALLED ||
            verdict == INST_DI_V_INSTALLED_RESTART) {
            ops->Changed();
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
    if (failed == 0 && !external_install()) failed++;
    if (failed == 0 && (pfwMode == INST_VSD_SELECTED ||
                        pfwMode == INST_VSD_DESELECTED)) {
        int code = ops->PfwRun(pfwMode);

        failed += code == INST_EXIT_FAILED;
        restart |= code == INST_EXIT_RESTART;
        steps += code == INST_EXIT_STEPS;
    }
    if (extSelected) restart = 1;
    if ((!netChoice || failed == 0) && !net_write()) {
        say("RdcUsbCmNet could not be written whole.\n");
        failed++;
    }
    if (netChoice != 0 || ops->Opts->NoTbNet) restart = 1;
    /* Task 19.4: the machine-wide /set values, after the controllers.
     * /defaults clears the recorded ones instead, then drops their SET
     * lines, as the NT route does. */
    if (ops->Opts->Defaults) {
        if (!set_defaults_clear()) {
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
    {
        int code = gb_run(failed, restart, steps, allOk);

        /* The record's SUM lines, pruned at the end of the run (design
         * record 0071, section 8): a file now this package's bytes keeps
         * its new hash alone, a file gone keeps none, a file still an
         * earlier package's keeps them all for the uninstall. */
        sums_prune();
        if (!record_write()) {
            return record_failed();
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
static void remove_copies(const char *dir, const char *pattern, int byName,
                          int *failed, int *steps, const char *as)
{
    WIN32_FIND_DATAA fd;
    HANDLE f;
    char find[W95_PATH];
    char path[W95_PATH];
    char hash[65];
    DWORD e;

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
        return;
    }
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            continue;
        }
        join(path, sizeof(path), dir, fd.cFileName);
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
        }
        SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
        if (DeleteFileA(path)) {
            say("%s: removed\n", path);
            ops->Changed();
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
}

/* A machine-wide setting value deleted by name (task 19.4), the key left
 * where it existed before or still holds another value; an empty key is
 * removed. 1 done (or nothing there), 0 failed. */
static int w95_set_delete(const char *name)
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

static int audio_recorded(const char *name)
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

        if (!audio_recorded(name)) continue;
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

int inst_w95_uninstall(void)
{
    char dir[W95_PATH];
    char line[64];
    char hash[65];
    char detail[256];
    W95_USBD_SEEN now;
    static W95_CTL c;
    int classOnly;
    int byName = 0;
    int failed = 0;
    int restart = 0;
    int steps = 0;
    int verdict;
    int take;
    int i;

    cmModels[0] = '\0';
    recState = record_read(!ops->Opts->List);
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
        byName = 1;
        if (!scan()) {
            return INST_EXIT_REFUSED;
        }
        for (i = 0; i < nCtl; i++) {
            if (ctls[i].Ctrl.Owner == STK_O_OURS) {
                inst_w95_rec_ctl(&rec, ctls[i].Id);
            }
        }
        if (package_read(1)) {
            package_sums(0);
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
        "hidclass.sys, rdcuser.sys, rdcucm.sys, rdcunet.sys and rdcumsc.sys) in %s\\SYSTEM32\\DRIVERS, "
        "and the storage\n  port driver file (rdcumsio.pdr) in "
        "%s\\SYSTEM\\IOSUBSYS%s\n", winDir, winDir, byName ? "" : ", where they "
        "are the\n  bytes of a package installed");
    for (i = 0; i < W95_AUDIO_FILES; i++) {
        if (audio_recorded(audioName[i])) {
            say("  the recorded USB audio and MIDI files, where their bytes match\n");
            break;
        }
    }
    if (rec.Usbd) {
        say("  usbd.sys (%s), where it is still the file this package "
            "put there\n", rec.UsbdPath);
    } else if (byName) {
        say("  usbd.sys, where its version resource is this project's\n");
    }
    for (i = 0; i < rec.SetCount; i++) {
        say("  the saved setting %s (HKLM\\%s)\n", rec.SetName[i],
            INST_MW_KEY);
    }
    if (ops->Opts->List) {
        (void)ops->PfwRun(INST_VSD_UNINSTALL);
        say("(/list: nothing will be changed.)\n");
        return INST_EXIT_DONE;
    }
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
        verdict = ops->HelperJob(INST_DI_REMOVE, c.Id, "", NULL, 0, 0, detail,
                                 sizeof(detail));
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
    {
        int code = ops->PfwRun(INST_VSD_UNINSTALL);

        failed += code == INST_EXIT_FAILED;
        restart |= code == INST_EXIT_RESTART;
        steps += code == INST_EXIT_STEPS;
    }
    /* 2. The INFs, ours and SETUPX's copies of them, by their bytes; the
     * images while they are a package's bytes. */
    join(dir, sizeof(dir), winDir, "INF\\OTHER");
    remove_copies(dir, "*.INF", byName, &failed, &steps, NULL);
    join(dir, sizeof(dir), winDir, "INF");
    remove_copies(dir, "*.INF", byName, &failed, &steps, NULL);
    join(dir, sizeof(dir), winDir, "SYSTEM32\\DRIVERS");
    if (!byName) remove_copies(dir, "libusb0.sys", 0, &failed, &steps, "libusb0.sys");
    remove_copies(dir, "rdcuxhci.sys", byName, &failed, &steps, NULL);
    remove_copies(dir, "rdcuehci.sys", byName, &failed, &steps, NULL);
    remove_copies(dir, "rdcuhdu.sys", byName, &failed, &steps, NULL);
    remove_copies(dir, "hidclass.sys", byName, &failed, &steps, NULL);
    remove_copies(dir, "rdcucm.sys", byName, &failed, &steps, NULL);
    remove_copies(dir, "rdcunet.sys", byName, &failed, &steps, NULL);
    remove_copies(dir, "rdcuser.sys", byName, &failed, &steps, NULL);
    remove_copies(dir, "rdcuprn.sys", byName, &failed, &steps, NULL);
    remove_copies(dir, "rdcumsc.sys", byName, &failed, &steps, NULL);
    if (!byName) audio_remove(&failed, &steps);
    join(dir, sizeof(dir), winDir, "SYSTEM\\IOSUBSYS");
    remove_copies(dir, "rdcumsio.pdr", byName, &failed, &steps, NULL);
    /* A lost record never grants ownership of these DLLs by name. */
    join(dir, sizeof(dir), winDir, "SYSTEM");
    remove_copies(dir, "rdcupg.dll", 0, &failed, &steps, "rdcupg.dll");
    if (prn_unregister()) {
        remove_copies(dir, "rdcuprmn.dll", 0, &failed, &steps, "rdcuprmn.dll");
    } else {
        say("The printer monitor registration is unowned or unreadable: left.\n");
        failed++;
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
        if (!w95_set_delete(instValues[i].Name)) {
            failed++;
        }
    }
    if (inst_w95_rec_has_set(&rec, "RdcUsbCmNet") &&
        !w95_set_delete("RdcUsbCmNet")) failed++;
    /* 4. The record, once nothing it names is left to do, its two other
     * names (record_write's) first and its own last; kept otherwise for
     * the next uninstall. */
    join(dir, sizeof(dir), winDir, W95_REC_NAME);
    if (failed == 0 && steps == 0) {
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
