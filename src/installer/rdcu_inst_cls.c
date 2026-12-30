/* rdcu_inst_cls.c - the class drivers the package carries as INF-only
 * packages, and the way each goes. See rdcu_inst_cls.h. Pure C, no Windows
 * header.
 *
 * The systems are those of design record 0012, section 11.3, and of
 * rdc-usb-function-drivers' src/class/inf/README.md; the ids are the class ids
 * of each INF's models, and for rdcucdc.inf also the protocol 01 (AT
 * commands) form of its id, by which a modem's INF binds such a device. */

#include <stdio.h>
#include <string.h>

#include "rdcu_inst_core.h"
#include "rdcu_inst_nusb.h"
#include "rdcu_inst_stk.h"
#include "rdcu_inst_cls.h"

#define V(major, minor) ((major) * 256U + (minor))

/* The readings (ReadMin, ReadMax): none passes. rdc-usb-function-drivers'
 * docs/testing/inf-packages.md reads rdcucdc.inf bound on 2000 to an RNDIS
 * device, not a CDC ACM one, and rdcurnds.inf on XP left in problem code
 * 10; the other four were read as altered copies only (question 650). */
const INST_CLS instCls[INST_CLS_COUNT] = {
    { "rdcuflp9.inf", 0, V(4, 10), V(4, 10), 1,
      { "USB\\Class_08&SubClass_04&Prot_00",
        "USB\\Class_08&SubClass_04&Prot_01", NULL }, 0, 0, INST_TIER_CLASS, "rdcuflp9" },
    { "rdcuflpm.inf", 0, V(4, 90), V(4, 90), 0,
      { "USB\\Class_08&SubClass_04&Prot_00",
        "USB\\Class_08&SubClass_04&Prot_01", NULL }, 0, 0, INST_TIER_CLASS, "rdcuflpm" },
    { "rdcuprnm.inf", 0, V(4, 90), V(4, 90), 0,
      { "USB\\Class_07&SubClass_01&Prot_01",
        "USB\\Class_07&SubClass_01&Prot_02", NULL }, 0, 0, INST_TIER_CLASS, "rdcuprnm" },
    { "rdcuptpm.inf", 0, V(4, 90), V(4, 90), 0,
      { "USB\\Class_06&SubClass_01&Prot_01", NULL }, 0, 0, INST_TIER_CLASS, "rdcuptpm" },
    { "rdcuflpn.inf", 1, V(5, 0), V(10, 0), 0,
      { "USB\\Class_08&SubClass_04&Prot_00",
        "USB\\Class_08&SubClass_04&Prot_01", NULL }, 0, 0, INST_TIER_CLASS, "rdcuflpn" },
    { "rdcucdc.inf", 1, V(5, 0), V(10, 0), 0,
      { "USB\\Class_02&SubClass_02", "USB\\Class_02&SubClass_02&Prot_01",
        NULL }, 0, 0, INST_TIER_CLASS, "rdcucdc" },
    { "rdcurnds.inf", 1, V(5, 1), V(6, 1), 0,
      { "USB\\Class_02&SubClass_02&Prot_FF",
        "USB\\Class_E0&SubClass_01&Prot_03",
        "USB\\Class_EF&SubClass_01&Prot_01",
        "USB\\Class_EF&SubClass_04&Prot_01", NULL }, 0, 0, INST_TIER_CLASS, "rdcurnds" }
};

int inst_cls_carried(const INST_CLS *c, int nt)
{
    return (c->Nt != 0) == (nt != 0);
}

int inst_cls_for(const INST_CLS *c, const struct _INST_ENV *env)
{
    unsigned int v = V((unsigned int)env->Major, (unsigned int)env->Minor);

    return (env->Arch == INST_ARCH_X86 ||
            (env->Nt && env->Arch == INST_ARCH_AMD64)) &&
           inst_cls_carried(c, env->Nt) && v >= c->Min && v <= c->Max;
}

int inst_cls_ours(const char *text)
{
    char line[INST_LINE_CHARS];
    char key[INST_LINE_CHARS];
    char value[INST_LINE_CHARS];
    char name[INST_LINE_CHARS];
    const char *p = inst_inf_section(text, "Version");

    while ((p = inst_inf_line(p, line, sizeof(line))) != NULL) {
        if (inst_inf_kv(line, key, sizeof(key), value, sizeof(value)) &&
            inst_eq(key, "Provider") &&
            inst_inf_field(value, 0, name, sizeof(name)) &&
            inst_inf_expand(text, name, value, sizeof(value))) {
            return inst_eq(value, "Retro Driver Consortium");
        }
    }
    return 0;
}

int inst_cls_enum_more(unsigned long result)
{
    /* ERROR_SUCCESS, ERROR_MORE_DATA; ERROR_NO_MORE_ITEMS. */
    if (result == 0UL || result == 234UL) {
        return INST_CLS_ENUM_MORE;
    }
    return result == 259UL ? INST_CLS_ENUM_END : INST_CLS_ENUM_ERROR;
}

int inst_cls_dir(unsigned long attrs, unsigned long error)
{
    if (attrs == 0xFFFFFFFFUL) {
        /* ERROR_FILE_NOT_FOUND, ERROR_PATH_NOT_FOUND. */
        return error == 2UL || error == 3UL ? INST_CLS_D_ABSENT :
               INST_CLS_D_UNREAD;
    }
    /* FILE_ATTRIBUTE_DIRECTORY, FILE_ATTRIBUTE_REPARSE_POINT. */
    return (attrs & 0x10UL) != 0 && (attrs & 0x400UL) == 0 ?
           INST_CLS_D_FOLDER : INST_CLS_D_FOREIGN;
}

/* 1 when text up to end (NULL: its end) holds a class, storage protocol or child marker. */
static int has_word(const char *text, const char *end)
{
    const char *p;
    const char *w;

    for (p = text; p != end && *p != '\0'; p++) {
        if (*p == 's' || *p == 'S') {
            w = "subclass_";
        } else if (*p == 'p' || *p == 'P') {
            w = "prot_50";
        } else if (*p == 'g' || *p == 'G') {
            w = "gensfloppy";
        } else {
            continue;
        }
        if (inst_eqn(p, w, strlen(w))) {
            return 1;
        }
    }
    return 0;
}

int inst_cls_may(const char *text)
{
    char line[INST_LINE_CHARS];
    char full[2 * INST_LINE_CHARS];
    const char *p;
    const char *start = text;
    const char *end;
    size_t n;
    int at = 0;     /* the line's '=' seen (1), then a comma (2);
                       3 once its tokens were expanded               */

    if (has_word(text, NULL)) {
        return 1;
    }
    for (p = text; *p != '\0'; p++) {
        if (*p == '\n' || *p == '\r') {
            at = 0;
            start = p + 1;
        } else if (*p == '=' && at == 0) {
            at = 1;
        } else if (*p == ',' && at == 1) {
            at = 2;
        } else if (*p == '%' && at == 2) {
            for (end = p; *end != '\0' && *end != '\n' && *end != '\r';
                 end++) {
            }
            n = (size_t)(end - start);
            if (n >= sizeof(line)) {
                return 1;
            }
            memcpy(line, start, n);
            line[n] = '\0';
            inst_stk_inf_expand(text, strchr(line, '=') + 1, full,
                                sizeof(full));
            if (strlen(full) + 1 >= sizeof(full) || has_word(full, NULL)) {
                return 1;
            }
            p = end - 1;
            at = 3;
        }
    }
    return 0;
}

int inst_cls_way(const INST_CLS *c, const struct _INST_ENV *env, int pack,
                 int child, int served)
{
    if (!inst_cls_for(c, env)) {
        return INST_CLS_OUT;
    }
    if (c->Pack && (pack == 0 || child == 0)) {
        return INST_CLS_NOPACK;
    }
    if (served > 0) {
        return INST_CLS_SERVED;
    }
    if (served < 0 || (c->Pack && (pack < 0 || child < 0))) {
        return INST_CLS_UNREAD;
    }
    /* The third way: 2000 and later alone, where the install by device id
     * is UpdateDriverForPlugAndPlayDevices'; 98 SE and ME have no such
     * call (question 1274). */
    if (env->Nt && inst_cls_read(c, env)) {
        return INST_CLS_STAGE;
    }
    return INST_CLS_NOREADING;
}

int inst_cls_copied(int way)
{
    return way >= INST_CLS_SERVED;
}

int inst_cls_read(const INST_CLS *c, const struct _INST_ENV *env)
{
    unsigned int v = V((unsigned int)env->Major, (unsigned int)env->Minor);

    return c->ReadMin != 0 && inst_cls_for(c, env) && v >= c->ReadMin &&
           v <= c->ReadMax;
}

int inst_cls_keep_staged(int way)
{
    return way == INST_CLS_STAGE;
}

int inst_cls_oem_name(const char *path, char *out, size_t cap)
{
    const char *p = path;
    const char *s;
    size_t n;
    size_t i;

    out[0] = '\0';
    if (path == NULL) {
        return 0;
    }
    for (s = path; *s != '\0'; s++) {
        if (*s == '\\' || *s == '/' || *s == ':') {
            p = s + 1;
        }
    }
    n = strlen(p);
    /* oem, at least one digit and nothing else, .inf: Windows' own form. */
    if (n < 8 || n >= cap || !inst_eqn(p, "oem", 3) ||
        !inst_eq(p + n - 4, ".inf")) {
        return 0;
    }
    for (i = 3; i < n - 4; i++) {
        if (p[i] < '0' || p[i] > '9') {
            return 0;
        }
    }
    memcpy(out, p, n + 1);
    return 1;
}

void inst_cls_line(const INST_CLS *c, int way, const char *by, char *out,
                   size_t cap)
{
    char s[200];

    s[0] = '\0';
    if (way == INST_CLS_NOPACK) {
        sprintf(s, "%s: left out, no USB storage driver for it here",
                c->Inf);
    } else if (way == INST_CLS_SERVED) {
        sprintf(s, "%s: copied, not installed (%.64s has a driver)", c->Inf,
                by);
    } else if (way == INST_CLS_STAGE) {
        sprintf(s, "%s: copied, staged and installed (no driver here serves "
                "it)", c->Inf);
    } else if (way == INST_CLS_UNREAD) {
        sprintf(s, "%s: copied only: service could not be read", c->Inf);
    } else if (way == INST_CLS_NOREADING) {
        sprintf(s, "%s: copied only: no passing reading for this system", c->Inf);
    }
    inst_copy(out, s, cap);
}

int inst_cls_once(char *said, size_t cap, const char *path)
{
    if (inst_eq(said, path)) {
        return 0;
    }
    inst_copy(said, path, cap);
    return 1;
}

/* ---- the manufacturer set (question 1827) ---------------------------------- */

/* Manufacturer INFs from the function-driver pin: the Windows 2000 CDC
 * modem and the 98/ME Realtek readers (undecorated models). */
const INST_MFR instMfr[INST_MFR_COUNT] = {
    { "rdcucdcm.inf", INST_FAM_NT86, V(5, 0), V(5, 0), INST_TIER_MFR, "rdcucdcm", 1 },
    { "rdcurtsm.inf", INST_FAM_9X, V(4, 10), V(4, 90), INST_TIER_MFR, "rdcurtsm", 1 }
};

int inst_mfr_for(const INST_MFR *m, const struct _INST_ENV *env)
{
    unsigned int v = V((unsigned int)env->Major, (unsigned int)env->Minor);

    return m->Declared && inst_family(env->Nt, env->Arch) == m->Fam && v >= m->Min &&
           v <= m->Max;
}

void inst_mfr_line(const INST_MFR *m, const struct _INST_ENV *env,
                   char *out, size_t cap)
{
    char s[200];

    s[0] = '\0';
    if (inst_mfr_for(m, env)) {
        sprintf(s, "%s: in the package, not copied", m->Inf);
    }
    inst_copy(out, s, cap);
}

/* ---- the 98/ME bridges (design record 0063, sections 2 and 7) -------------- */

/* The storage bridge first, as it was staged before the UAS bridge came;
 * the UAS bridge's names are those rdc-usb-function-drivers' design record
 * 0047, section 7, gives the UAS image's side (question 1053 there). */
const INST_PDR instPdr[INST_PDR_COUNT] = {
    { "rdcumsio.inf", "rdcumsio.pdr", "storage bridge", 1 },
    { "rdcuasio.inf", "rdcuasio.pdr", "UAS bridge", 0 }
};

int inst_pdr_way(const INST_PDR *p, const struct _INST_ENV *env)
{
    unsigned int v = V((unsigned int)env->Major, (unsigned int)env->Minor);

    if (env->Nt) {
        return INST_PDR_OUT;
    }
    if (v == V(4, 0)) {
        return p->On95 ? INST_PDR_95 : INST_PDR_OUT;
    }
    if (v == V(4, 10) || v == V(4, 90)) {
        return INST_PDR_STAGE;
    }
    return INST_PDR_OUT;
}

void inst_pdr_line(const INST_PDR *p, int way, char *out, size_t cap)
{
    char s[200];

    s[0] = '\0';
    if (way == INST_PDR_STAGE) {
        /* Printed under the bridge's plan line with two spaces before it,
         * so within 77 characters: a line the console would wrap fails the
         * console's self-test. */
        sprintf(s, "%s copied to SYSTEM\\IOSUBSYS, %s to the INF folder",
                p->Pdr, p->Inf);
    } else if (way == INST_PDR_95) {
        sprintf(s, "%s and %s: not served (95's upper side is class task "
                "5.3)", p->Inf, p->Pdr);
    }
    inst_copy(out, s, cap);
}

/* ---- the storage front end (design record 0072, section 3) ----------------- */

int inst_cls_stor_carried(int haveInf, int haveSys)
{
    return haveInf && haveSys;
}

int inst_cls_stor_stage(int carried, int bridge, int outcome, int chosen,
                        int noStorage)
{
    return carried && bridge && outcome == NUSB_CLEAN && chosen &&
           !noStorage;
}

int inst_cls_stor_pending(int carried, int outcome, int chosen, int noStorage)
{
    return carried && outcome == NUSB_CLEAN && chosen && !noStorage;
}

int inst_cls_stor_put_done(int put)
{
    return put == 1;
}

/* 98 first edition and 98 SE: 4.10. */
const INST_TST instTst[INST_TST_COUNT] = {
    { "UAC1", "TEST\\UAC1", "USBDRV\\test\\uac1\\98-me", 0, V(4, 10), V(4, 10),
      { "rdcuuac1.inf", "rdcuuac1.sys", "README.TXT" },
      INST_TIER_TEST, "rdcuuac1" }
};

int inst_tst_carried(const INST_TST *t, int nt)
{
    return (t->Nt != 0) == (nt != 0);
}

int inst_tst_for(const INST_TST *t, const struct _INST_ENV *env)
{
    unsigned int v = V((unsigned int)env->Major, (unsigned int)env->Minor);

    return inst_tst_carried(t, env->Nt) && v >= t->Min && v <= t->Max;
}

/* Design record 0002 section 9.7. No row is inferred from a source folder. */
const INST_FN instFn[INST_FN_COUNT] = {
    { "rdcuflp9", INST_TIER_CLASS }, { "rdcuflpm", INST_TIER_CLASS },
    { "rdcuprnm", INST_TIER_CLASS }, { "rdcuptpm", INST_TIER_CLASS },
    { "rdcuflpn", INST_TIER_CLASS }, { "rdcucdc", INST_TIER_CLASS },
    { "rdcurnds", INST_TIER_CLASS }, { "rdcumsc", INST_TIER_BASIC },
    { "rdcuas", INST_TIER_BASIC }, { "rdcucdcm", INST_TIER_MFR },
    { "hidclass", INST_TIER_BASIC }, { "rdcurtsm", INST_TIER_MFR },
    { "rdcuvdu", INST_TIER_CLASS }, { "rdcuuac1", INST_TIER_TEST },
    { "rdcupad", INST_TIER_MFR }, { "rdcumidi", INST_TIER_CLASS },
    { "rdcuprn", INST_TIER_CLASS }, { "rdcuser", INST_TIER_CLASS },
    { "rdcuaud", INST_TIER_CLASS }
};

const char instFnAllDescription[] =
    "Select all eligible Class and Manufacturer drivers and UAS where offered. "
    "Clear the box to restore your previous choices.";

/* Keep the version wording in step with inst_fn_for (test_cls). */
static const char *const fnDescriptions[INST_FN_COUNT] = {
    "USB floppy driver for external USB floppy drives."
    " For Windows 98 SE.",
    "USB floppy support for external drives using ME's storage driver."
    " For Windows ME.",
    "USB printer support for printers using ME's USB print driver."
    " For Windows ME.",
    "Picture Transfer Protocol (PTP) support for digital still cameras."
    " For Windows ME.",
    "USB floppy support for external drives using Windows' storage driver."
    " For Windows 2000 through 10.",
    "CDC serial ports for USB modems and development boards."
    " For Windows 2000 through 10.",
    "RNDIS networking for USB Ethernet gadgets and tethered phones."
    " For Windows XP through 7.",
    "Bulk-Only mass storage for USB flash drives and external disks."
    " For Windows 98 SE and ME.",
    "USB Attached SCSI (UAS) for compatible drives and disk enclosures."
    " For Windows 98 SE, ME and 2000 through 7.",
    "CDC modem support for supported USB dial-up and cellular modems."
    " For Windows 2000 x86.",
    "HID class support for input devices such as keyboards and mice."
    " For Windows 95 and NT 3.1 through 4.0.",
    "Mass storage support for matching Realtek USB memory-card readers."
    " For Windows 98 SE and ME.",
    "USB Video Class support for webcams, including the RDC camera tool."
    " For Windows 98 SE, ME, 2000 and XP x86.",
    "",
    "USB gamepad driver for supported controllers and joysticks."
    " For Windows 98 SE, ME and 2000 through Vista.",
    "",
    "USB printing and a printer port for compatible USB printers."
    " For Windows 98 SE.",
    "USB serial ports for supported USB-to-serial adapters."
    " For Windows 98 SE, ME, 2000 and XP, and 64-bit Vista and 7.",
    "USB audio playback and recording, and USB MIDI, for headsets, "
    "sound adapters, keyboards and controllers.",
};

const char *inst_fn_description(int row)
{
    return row >= 0 && row < INST_FN_COUNT ? fnDescriptions[row] : "";
}

const char *inst_fn_group_description(int tier)
{
    switch (tier) {
    case INST_TIER_BASIC:
        return "Basic drivers such as USB Mass Storage and UAS start selected "
               "where Windows needs them.";
    case INST_TIER_CLASS:
        return "Class drivers such as audio, MIDI and video start selected "
               "on a first install.";
    case INST_TIER_MFR:
        return "Setup names the devices it detects. The rest are listed under "
               "one box. These choices start clear on a first install.";
    default:
        return "";
    }
}

int inst_fn_release(int row)
{
    return row >= INST_FN_GAMEPAD && row <= INST_FN_SERIAL;
}

const char *inst_fn_release_file(int row, const INST_ENV *env, int file)
{
    unsigned int v = V(env->Major, env->Minor);
    int x86 = env->Arch == INST_ARCH_X86;
    int x64 = env->Arch == INST_ARCH_AMD64;
    int win9x = !env->Nt && x86 && (v == V(4, 10) || v == V(4, 90));
    int win2k = env->Nt && x86 && v == V(5, 0);
    int xp = env->Nt && (v == V(5, 1) || (x64 && v == V(5, 2)));
    int vista = env->Nt && v == V(6, 0);

    /* Only the 64-bit serial set has a fourth member, its catalog. */
    if (file < 0 || file > (row == INST_FN_SERIAL ? 3 : 2) || (!x86 && !x64)) {
        return NULL;
    }
    switch (row) {
    case INST_FN_GAMEPAD:
        /* rdcupadx.inf describes XP and Vista. Its sections are decorated
         * by architecture, so they alone do not express the Vista ceiling. */
        if (win9x || win2k || xp || vista) {
            if (file == 0) {
                return win9x ? "rdcupad9.inf" : win2k ? "rdcupad2.inf" :
                                                       "rdcupadx.inf";
            }
            return file == 1 ? "rdcupad.sys" : x64 ? "rdcupad.cat" : NULL;
        }
        break;
    case INST_FN_MIDI:
        /* [Models] serves 9x and 2000. XP and later have decorated models. */
        if (win9x || win2k || (env->Nt && v >= V(5, 1) && v <= V(10, 0))) {
            return file == 0 ? "rdcumidi.inf" : file == 1 ? "rdcumidi.sys" :
                   x64 ? "rdcumidi.cat" : NULL;
        }
        break;
    case INST_FN_PRINTER:
        /* On ME the separate rdcuprnm.inf binds the system driver. */
        if (win9x && v == V(4, 10)) {
            return file == 0 ? "rdcuprn.inf" : file == 1 ? "rdcuprn.sys" :
                                                         "rdcuprmn.dll";
        }
        break;
    case INST_FN_SERIAL:
        /* XP x64 and 64-bit Vista and 7 read the NTamd64 models of the
         * same two INFs, signed by the set's catalog (design record 0280). */
        if ((win9x && (v == V(4, 90) || env->Build == 1998 ||
                       env->Build >= 2222)) || win2k || (xp && x86) ||
            (x64 && env->Nt && v >= V(5, 2) && v <= V(6, 1))) {
            if (file == 3) {
                return x64 ? "rdcuser.cat" : NULL;
            }
            return file == 0 ? (win9x ? "rdcuser9.inf" : "rdcuser2.inf") :
                   file == 1 ? "rdcuser.sys" : win9x ? "rdcusrpd.vxd" : "rdcuserc.inf";
        }
        break;
    }
    return NULL;
}

int inst_fn_for(int row, const INST_ENV *env)
{
    unsigned int v = V(env->Major, env->Minor);
    if (row < 0 || row >= INST_FN_COUNT) {
        return 0;
    }
    if (inst_fn_release(row)) {
        return inst_fn_release_file(row, env, 0) != NULL;
    }
    if (row < INST_CLS_COUNT) {
        return inst_cls_for(&instCls[row], env);
    }
    if (row == INST_FN_STORAGE) {
        return env->Arch == INST_ARCH_X86 && !env->Nt &&
               (v == V(4, 10) || v == V(4, 90));
    }
    if (row == INST_FN_UAS) {
        if (env->Nt) {
            return (env->Arch == INST_ARCH_X86 || env->Arch == INST_ARCH_AMD64) &&
                   v >= V(5, 0) && v <= V(6, 1);
        }
        return env->Arch == INST_ARCH_X86 &&
               (v == V(4, 10) || v == V(4, 90));
    }
    if (row == INST_FN_MFR) {
        return inst_mfr_for(&instMfr[0], env);
    }
    if (row == INST_FN_REALTEK) {
        return env->Arch == INST_ARCH_X86 && inst_mfr_for(&instMfr[1], env);
    }
    if (row == INST_FN_UAC1) {
        return inst_tst_for(&instTst[0], env);
    }
    if (row == INST_FN_AUDIO) {
        return env->Nt ?
               (env->Arch == INST_ARCH_X86 && v >= V(5, 0) && v <= V(10, 0)) ||
               (env->Arch == INST_ARCH_AMD64 && v >= V(5, 2) && v <= V(10, 0)) :
               env->Arch == INST_ARCH_X86 && (v == V(4, 10) || v == V(4, 90));
    }
    if (row == INST_FN_VIDEO) {
        return env->Arch == INST_ARCH_X86 &&
               (env->Nt ? v == V(5, 0) || v == V(5, 1) :
                v == V(4, 10) || v == V(4, 90));
    }
    return env->Arch == INST_ARCH_X86 &&
           (env->Nt ? v >= V(3, 10) && v <= V(4, 0) : v == V(4, 0));
}

/* The bulk and group switches predate the page split. Keep the rows
 * they controlled even when an offer moves to another page. */
static int fn_switch_tier(int row)
{
    if (row == INST_FN_UAS) return INST_TIER_CLASS;
    if (row == INST_FN_FLOPPY_NT) return INST_TIER_BASIC;
    return instFn[row].Tier;
}

/* Only Audio participates in selection. MIDI keeps its own install row. */
static void fn_sync_ticks(INST_FN_STATE *s)
{
    s->Tick[INST_FN_UAC1] = s->BeforeAll[INST_FN_UAC1] = 0;
    s->Tick[INST_FN_MIDI] = s->Tick[INST_FN_AUDIO];
    s->BeforeAll[INST_FN_MIDI] = s->BeforeAll[INST_FN_AUDIO];
}

int inst_fn_offer(int row)
{
    int tier;
    if (row < 0 || row >= INST_FN_COUNT || row == INST_FN_MIDI) return 0;
    tier = fn_switch_tier(row);
    return tier == INST_TIER_CLASS || tier == INST_TIER_MFR;
}

void inst_fn_all(INST_FN_STATE *s, const INST_ENV *env, const int *blocked,
                 int tick)
{
    int i;
    if (s->All == tick) {
        fn_sync_ticks(s);
        return;
    }
    s->All = 0;
    for (i = 0; i < INST_FN_COUNT; i++) {
        if (i == INST_FN_MIDI || instFn[i].Tier == INST_TIER_TEST) {
            continue;
        }
        if (tick && inst_fn_offer(i) && inst_fn_for(i, env) &&
            (blocked == NULL || !blocked[i])) {
            s->All = 1;
            s->BeforeAll[i] = s->Tick[i] + 1;
            s->Tick[i] = 1;
        } else if (s->BeforeAll[i]) {
            s->Tick[i] = s->BeforeAll[i] - 1;
            s->BeforeAll[i] = 0;
        }
    }
    fn_sync_ticks(s);
}

void inst_fn_first(INST_FN_STATE *s, const INST_ENV *env, const int *served,
                   const int *installed)
{
    int i;
    memset(s, 0, sizeof(*s));
    for (i = 0; i < INST_FN_COUNT; i++) {
        if (i == INST_FN_MIDI || instFn[i].Tier == INST_TIER_TEST) {
            continue;
        }
        s->Tick[i] = inst_fn_for(i, env) &&
            (installed != NULL ?
             (installed[i] != 0 ||
              (i == INST_FN_AUDIO && installed[INST_FN_MIDI] != 0)) :
             (instFn[i].Tier == INST_TIER_BASIC && served[i] == 0) ||
             instFn[i].Tier == INST_TIER_CLASS);
    }
    /* One box: an earlier install that had either half starts it ticked;
     * one that had neither keeps it clear. */
    fn_sync_ticks(s);
}

void inst_fn_tick(INST_FN_STATE *s, const INST_ENV *env, int row, int tick)
{
    if (row == INST_FN_MIDI) row = INST_FN_AUDIO;
    if (inst_fn_for(row, env) && instFn[row].Tier != INST_TIER_TEST &&
        !s->BeforeAll[row]) {
        s->Tick[row] = tick != 0;
    }
    fn_sync_ticks(s);
}

void inst_fn_group(INST_FN_STATE *s, const INST_ENV *env, int tier, int tick)
{
    int i;
    for (i = 0; i < INST_FN_COUNT; i++) {
        if (i != INST_FN_MIDI && instFn[i].Tier == tier) {
            inst_fn_tick(s, env, i, tick);
        }
    }
    fn_sync_ticks(s);
}

int inst_fn_group_state(const INST_FN_STATE *s, const INST_ENV *env, int tier)
{
    int i, n = 0, ticks = 0;
    for (i = 0; i < INST_FN_COUNT; i++) {
        if (i != INST_FN_MIDI && instFn[i].Tier != INST_TIER_TEST &&
            instFn[i].Tier == tier && inst_fn_for(i, env)) {
            n++;
            ticks += s->Tick[i] != 0;
        }
    }
    return ticks == 0 ? 0 : ticks == n ? 1 : 2;
}

int inst_fn_way(const INST_FN_STATE *s, const INST_ENV *env, int row,
                 int served, int way)
{
    if (!inst_fn_for(row, env) || !s->Tick[row]) {
        return INST_CLS_OUT;
    }
    if (way == INST_CLS_OUT || way == INST_CLS_NOPACK) {
        return way;
    }
    return served > 0 ? INST_CLS_SERVED : served < 0 ? INST_CLS_UNREAD : way;
}

int inst_fn_bridge(const INST_FN_STATE *s, const INST_ENV *env, int bridge)
{
    int row;
    if (bridge < 0 || bridge >= INST_PDR_COUNT) {
        return INST_PDR_OUT;
    }
    row = bridge == INST_PDR_STOR ? INST_FN_STORAGE : INST_FN_UAS;
    return inst_fn_for(row, env) && s->Tick[row] ?
           inst_pdr_way(&instPdr[bridge], env) : INST_PDR_OUT;
}

int inst_fn_validate(INST_OPTS *opts, const INST_ENV *env,
                     const int *blocked, char *line, size_t cap)
{
    int n, i;
    line[0] = '\0';
    for (n = 0; n < opts->ChoiceCount; n++) {
        INST_CHOICE *c = &opts->Choice[n];
        if (c->Tier != 0) {
            continue;
        }
        for (i = 0; i < INST_FN_COUNT; i++) {
            if (inst_eq(c->Id, instFn[i].Id)) {
                break;
            }
        }
        if (i == INST_FN_MIDI) i = INST_FN_AUDIO;
        if (i < INST_FN_COUNT && instFn[i].Tier != INST_TIER_TEST &&
            c->Alias && !c->Tick) {
            continue;
        }
        /* Design record 0288: an older command line's game pad choice is
         * taken out, so that nothing after this reads it. */
        if (i == INST_FN_GAMEPAD) {
            memmove(c, c + 1, (size_t)(opts->ChoiceCount - n - 1) * sizeof(*c));
            opts->ChoiceCount--;
            n--;
            continue;
        }
        if (i == INST_FN_COUNT || instFn[i].Tier == INST_TIER_TEST ||
            !inst_fn_for(i, env)) {
            char text[160];
            sprintf(text, "%s: unknown, test-only or not for this system", c->Id);
            inst_copy(line, text, cap);
            return 0;
        }
        if (c->Tick && blocked != NULL && blocked[i]) {
            char text[160];
            sprintf(text, "%s: left out: not carried in this package", instFn[i].Id);
            inst_copy(line, text, cap);
            return 0;
        }
        inst_copy(c->Id, instFn[i].Id, sizeof(c->Id));
    }
    return 1;
}

void inst_fn_apply(INST_FN_STATE *s, const INST_ENV *env, const INST_OPTS *opts,
                  const int *blocked)
{
    int n, i;
    for (n = 0; n < opts->ChoiceCount; n++) {
        const INST_CHOICE *c = &opts->Choice[n];
        if (c->Tier != 0) {
            for (i = 0; i < INST_FN_COUNT; i++) {
                if (i != INST_FN_MIDI && fn_switch_tier(i) == c->Tier &&
                    (!c->Tick || blocked == NULL || !blocked[i])) {
                    inst_fn_tick(s, env, i, c->Tick);
                }
            }
        } else {
            for (i = 0; i < INST_FN_COUNT; i++) {
                if (inst_eq(c->Id, instFn[i].Id)) {
                    inst_fn_tick(s, env, i, c->Tick);
                }
            }
        }
    }
    if (opts->AllClass) {
        inst_fn_all(s, env, blocked, 1);
    }
    fn_sync_ticks(s);
}

/* The Windows callbacks and the fault-injected host callbacks use this
 * same sequence. A failed intent write may itself have reached disk. */
void inst_fn_run(const INST_FN_IO *io, int remove, INST_FN_RUN *run)
{
    run->Ok = 0;
    run->Failed = INST_FN_TX_RECOVER;
    run->Left = 0;
    if (!io->Recover(io->Ctx)) {
        run->Left = 1;
        return;
    }
    if (remove) {
        run->Failed = INST_FN_TX_REMOVE;
        if (!io->Remove(io->Ctx)) {
            run->Left = 1;
            return;
        }
    } else {
        run->Failed = INST_FN_TX_BEGIN;
        if (!io->Begin(io->Ctx)) {
            goto undo;
        }
        run->Failed = INST_FN_TX_COPY;
        if (!io->Copy(io->Ctx)) {
            goto undo;
        }
        run->Failed = INST_FN_TX_STAGE;
        if (!io->Stage(io->Ctx)) {
            goto undo;
        }
        run->Failed = INST_FN_TX_READ;
        if (!io->Read(io->Ctx)) {
            goto undo;
        }
        run->Failed = INST_FN_TX_COMMIT;
        if (!io->Complete(io->Ctx)) {
            goto undo;
        }
        if (io->Notify != NULL) {
            io->Notify(io->Ctx);
        }
    }
    run->Ok = 1;
    run->Failed = 0;
    return;
undo:
    run->Left = !io->Undo(io->Ctx);
}

int inst_fn_storage_served(int scanned, int outcome, int part)
{
    if (outcome == NUSB_COHERENT && part == NUSB_PS_WHOLE) {
        return 1;
    }
    return scanned != 0 || outcome == NUSB_CLEAN ? scanned : -1;
}

int inst_fn_adopt_copy(int recorded, const char *actual, const char *incoming,
                       const char *owned)
{
    return recorded == 0 ? inst_eq(actual, incoming) :
           recorded == 1 && owned != NULL && inst_eq(actual, owned);
}

int inst_fn_record_parse(const char *v, INST_FN_RECORD *r)
{
    size_t n = strlen(v);
    size_t path = v[0] == '4' ? 208 : v[0] == '3' ? 143 : 78;
    size_t i;
    if (n < path + 4 || n - path >= sizeof(r->Path) ||
        (v[0] != '2' && v[0] != '3' && v[0] != '4') || v[1] != ' ' ||
        (v[2] != 'C' && v[2] != 'S') || v[3] != ' ' ||
        v[12] != ' ' || v[77] != ' ' || v[path - 1] != ' ' ||
        (path == 208 && v[142] != ' ') ||
        v[path + 1] != ':' || v[path + 2] != '\\' ||
        !((v[path] >= 'A' && v[path] <= 'Z') ||
          (v[path] >= 'a' && v[path] <= 'z'))) {
        return 0;
    }
    for (i = 4; i < path - 1; i++) {
        char ch = v[i];
        if (i != 12 && i != 77 && i != 142 && !((ch >= '0' && ch <= '9') ||
                                     (ch >= 'A' && ch <= 'F') ||
                                     (ch >= 'a' && ch <= 'f'))) {
            return 0;
        }
    }
    for (i = path; i < n; i++) {
        unsigned int ch = (unsigned char)v[i];
        if (ch < 32 || ch > 126 || ch == '|' || ch == '*' || ch == '?' ||
            ch == '"' || (ch == ':' && i != path + 1)) {
            return 0;
        }
    }
    r->Mode = v[2];
    memcpy(r->Token, v + 4, 8);
    r->Token[8] = '\0';
    memcpy(r->Hash, v + 13, 64);
    r->Hash[64] = '\0';
    if (path >= 143) {
        memcpy(r->ImageHash, v + 78, 64);
        r->ImageHash[64] = '\0';
    } else {
        r->ImageHash[0] = '\0';
    }
    r->CatalogHash[0] = '\0';
    if (path == 208) {
        memcpy(r->CatalogHash, v + 143, 64);
        r->CatalogHash[64] = '\0';
    }
    inst_copy(r->Path, v + path, sizeof(r->Path));
    return 1;
}

int inst_fn_record_owns(const INST_FN_RECORD *r, const char *expected,
                        const char *actualHash)
{
    return inst_eq(r->Path, expected) && inst_eq(r->Hash, actualHash);
}
