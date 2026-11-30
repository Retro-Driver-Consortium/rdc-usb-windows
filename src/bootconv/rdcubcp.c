/*
 * Pure conversion and recovery rules, design record 0002 section 9.8.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "rdcubcp.h"
#include <string.h>

typedef char RdcubWordSize[sizeof(RDCUB_U32) == 4 ? 1 : -1];

#define BIT(role) (1u << (role))
#define NT_FILES (BIT(RDCUB_PROVIDER) | BIT(RDCUB_HOST) | BIT(RDCUB_TAG))
#define SETUP_FILES (BIT(RDCUB_OEM) | BIT(RDCUB_CAT))
#define COMMON_FILES (BIT(RDCUB_MANIFEST) | BIT(RDCUB_FRONT))
#define NATIVE_FILES (BIT(RDCUB_XHC) | BIT(RDCUB_INF))
#define NT_RESOURCES (BIT(RDCUB_R_XHC) | BIT(RDCUB_R_MSC) | BIT(RDCUB_R_KEYS))
#define DRIVER_DIR "System32\\drivers\\"
#define IMAGE_DIR "\\SystemRoot\\" DRIVER_DIR
#define CCDB "Control\\CriticalDeviceDatabase\\"
#define DRIVERS "Services\\WDMHOST\\Drivers"
#define BOOT_DISK_WAIT_MS 25000u
#define PENDING "RdcUsbBootKeysPending"
#define NO_INDEX RDCUB_MAX_OPS
#define JOURNAL_OVERHEAD 120u

static const char *const folders[] = {
    0, "BOOT/CONVERT/NT", "BOOT/CONVERT/NT", "BOOT/CONVERT/NT",
    "BOOT/SETUP-NT/X86", "BOOT/SETUP-NT/X64", "BOOT/W9X"
};
static const char *const inputNames[] = {
    0, "RDCUBOOT.SYS", "WDMHOST.SYS", "RDCUBOOT.TAG", "TXTSETUP.OEM",
    0, "RDCUXHCI.SYS", "RDCUHLPR.SYS", 0, "RDCUMSBV.VXD",
    0, 0, 0, "RDCUXHCI", "RDCUEHCI", "RDCUHDU", "HIDCLASS", "RDCUMSC",
    "RDCUSER", "RDCUKEYS"
};
static const char *const driverNames[] = {
    "rdcuxhci", "rdcuehci", "rdcuhdu", "hidclass", "rdcumsc", "rdcuser"
};
static const char *const hubIds[] = {
    "USB#RDCUXHCI_ROOT_HUB", "USB#RDCUXHCI_HUB", "USB#RDCUXHCI_HUB30"
};
#define USB_CLASS "{36FC9E60-C465-11CF-8056-444553540000}"

static int oldNt(unsigned family)
{
#ifdef RDCU_SCOPE_98UP
    (void)family;
    return 0;
#else
    return family >= RDCUB_NT31 && family <= RDCUB_NT4;
#endif
}

static int pnpNt(unsigned family)
{
    return family == RDCUB_NTX86 || family == RDCUB_NTX64;
}

unsigned RdcubFamily(unsigned os, unsigned width)
{
    if (width == RDCUB_AMD64)
        return os == RDCUB_OS_XP || os == RDCUB_OS_2003 ? RDCUB_NTX64 : 0;
    if (width != RDCUB_X86) return 0;
    switch (os) {
#ifndef RDCU_SCOPE_98UP
    case RDCUB_OS_NT31: return RDCUB_NT31;
    case RDCUB_OS_NT35:
    case RDCUB_OS_NT351: return RDCUB_NT35;
    case RDCUB_OS_NT4: return RDCUB_NT4;
#endif
    case RDCUB_OS_W2K:
    case RDCUB_OS_XP:
    case RDCUB_OS_2003: return RDCUB_NTX86;
    case RDCUB_OS_98SE:
    case RDCUB_OS_ME: return RDCUB_W9X;
    }
    return 0;
}

const char *RdcubFamilyFolder(unsigned family)
{
#ifdef RDCU_SCOPE_98UP
    if (family < RDCUB_NTX86) return 0;
#endif
    return family <= RDCUB_W9X ? folders[family] : 0;
}

static unsigned required(unsigned family)
{
    if (oldNt(family)) return COMMON_FILES | BIT(RDCUB_WORKER) | SETUP_FILES | NT_FILES | NT_RESOURCES;
    if (pnpNt(family)) return COMMON_FILES | BIT(RDCUB_WORKER) | SETUP_FILES | NATIVE_FILES |
        (family == RDCUB_NTX86 ? BIT(RDCUB_HELPER) : 0);
    if (family == RDCUB_W9X) return COMMON_FILES | BIT(RDCUB_VXD) | BIT(RDCUB_INF);
    return 0;
}

static unsigned allowed(unsigned family)
{
    return required(family) | (oldNt(family) ?
        BIT(RDCUB_R_EHC) | BIT(RDCUB_R_HDU) | BIT(RDCUB_R_HID) | BIT(RDCUB_R_SER) : 0);
}

int RdcubSourcePath(unsigned family, unsigned role, char out[RDCUB_PATH])
{
    const char *leaf;
    if (!out || !role || role > RDCUB_R_KEYS || !(allowed(family) & BIT(role))) return 0;
    if (role >= RDCUB_R_XHC) {
        strcpy(out, inputNames[role]);
        return 1;
    }
    switch (role) {
    case RDCUB_MANIFEST: strcpy(out, "BOOT/CONVERT/SOURCES.TXT"); return 1;
    case RDCUB_FRONT:
        strcpy(out, family == RDCUB_W9X ? "BOOT/W9X/SETUP.EXE" : "BOOT/CONVERT/RDCUBOOT.EXE");
        return 1;
    case RDCUB_WORKER:
        strcpy(out, family == RDCUB_NTX64 ? "BOOT/CONVERT/X64/RDCUBOOT.EXE" :
                                            "BOOT/CONVERT/X86/RDCUBOOT.EXE");
        return 1;
    case RDCUB_CAT: leaf = oldNt(family) ? "RDCUBOOT.CAT" : "RDCUXHCI.CAT"; break;
    case RDCUB_INF: leaf = family == RDCUB_W9X ? "RDCUMSBV.INF" : "RDCUXHCI.INF"; break;
    default: leaf = inputNames[role]; break;
    }
    strcpy(out, folders[family]);
    strcat(out, "/");
    strcat(out, leaf);
    return 1;
}

static int upper(int c)
{
    return c >= 'a' && c <= 'z' ? c - ('a' - 'A') : c;
}

static int alnum(int c)
{
    c = upper(c);
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

static int hex(int c)
{
    c = upper(c);
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F');
}

static int same(const char *a, const char *b)
{
    while (*a && upper((unsigned char)*a) == upper((unsigned char)*b)) { ++a; ++b; }
    return upper((unsigned char)*a) == upper((unsigned char)*b);
}

static int prefix(const char *s, const char *p)
{
    while (*p && *s && upper((unsigned char)*s) == upper((unsigned char)*p)) { ++s; ++p; }
    return !*p;
}

static int bounded(const char *s, size_t cap)
{
    return memchr(s, 0, cap) != 0;
}

static int identity(const char s[RDCUB_NAME])
{
    unsigned i;
    if (!bounded(s, RDCUB_NAME) || !*s) return 0;
    for (i = 0; s[i]; ++i)
        if ((unsigned char)s[i] < 32 || (unsigned char)s[i] > 126) return 0;
    return 1;
}

static int nonzero(const RDCUB_HASH h)
{
    static const RDCUB_HASH zero = {0};
    return memcmp(h, zero, sizeof(zero)) != 0;
}

static int joined(char *out, size_t cap, const char *a, const char *b)
{
    if (strlen(a) + strlen(b) >= cap) return 0;
    strcpy(out, a);
    strcat(out, b);
    return 1;
}

/* Registry identifiers are single components. In particular an observed
 * hardware ID cannot supply an extra registry path separator. */
static int component(const char *s, int hash)
{
    if (!alnum((unsigned char)*s) && *s != '_') return 0;
    for (; *s; ++s)
        if (!alnum((unsigned char)*s) && *s != '_' && *s != '&' && *s != '-' &&
            *s != '{' && *s != '}' && *s != '+' && *s != '.' && *s != ' ' &&
            (!hash || *s != '#')) return 0;
    return 1;
}

int RdcubCddbId(const char *id, char out[RDCUB_NAME])
{
    unsigned i, sep = 0;
    if (!id || !out) return 0;
    for (i = 0; i < RDCUB_NAME - 1 && id[i]; ++i) {
        int c = (unsigned char)id[i];
        if (c == '\\') {
            if (sep || !i) return 0;
            sep = i;
            c = '#';
        } else if (!alnum(c) && c != '_' && c != '&' && c != '-' && c != '.' && c != '+')
            return 0;
        out[i] = (char)upper(c);
    }
    if (id[i] || !sep || sep + 1 == i || !alnum((unsigned char)out[sep + 1])) return 0;
    out[i] = 0;
    return 1;
}

int RdcubBackupName(unsigned ordinal, char out[13])
{
    unsigned i;
    if (!out || ordinal == 0 || ordinal > RDCUB_MAX_OPS) return 0;
    memcpy(out, "00000000.BAK", 13);
    for (i = 8; ordinal; ordinal /= 10) out[--i] = (char)('0' + ordinal % 10);
    return 1;
}

static const RDCUB_INPUT *input(const RDCUB_SOURCE *s, unsigned role)
{
    unsigned i;
    for (i = 0; i < s->Count; ++i)
        if (s->Input[i].Role == role) return &s->Input[i];
    return 0;
}

static int sourceValid(const RDCUB_SOURCE *s, unsigned family, unsigned controller)
{
    unsigned i, seen = 0, proof = RDCUB_VERIFIED, need = required(family);
    if (!need || s->Version != RDCUB_VERSION || s->Family != family ||
        s->Count > RDCUB_MAX_INPUTS) return 0;
    if (oldNt(family)) {
        proof |= RDCUB_CATALOG | RDCUB_HOST_CONTRACT;
        if (controller != RDCUB_XHCI) need |= BIT(RDCUB_R_EHC);
    } else if (pnpNt(family)) proof |= RDCUB_CATALOG | RDCUB_DEPENDENCIES | RDCUB_RETENTION;
    else proof |= RDCUB_OWN_BUILD | RDCUB_BRIDGE | RDCUB_HANDOFF;
    if ((s->Proof & proof) != proof || (s->Proof & ~255u)) return 0;
    for (i = 0; i < s->Count; ++i) {
        const RDCUB_INPUT *v = &s->Input[i];
        char path[RDCUB_PATH];
        unsigned machine = 0;
        if (!RdcubSourcePath(family, v->Role, path) || (seen & BIT(v->Role)) ||
            !bounded(v->Path, sizeof(v->Path)) || strcmp(path, v->Path) ||
            !v->Size || v->Size > RDCUB_MAX_IMAGE || !nonzero(v->Expected) ||
            memcmp(v->Expected, v->Actual, sizeof(RDCUB_HASH))) return 0;
        switch (v->Role) {
        case RDCUB_XHC:
        case RDCUB_WORKER: machine = family == RDCUB_NTX64 ? RDCUB_AMD64 : RDCUB_X86; break;
        case RDCUB_PROVIDER:
        case RDCUB_HOST:
        case RDCUB_HELPER:
        case RDCUB_VXD:
        case RDCUB_FRONT: machine = RDCUB_X86; break;
        default:
            if (v->Role >= RDCUB_R_XHC && v->Role < RDCUB_R_KEYS) machine = RDCUB_X86;
            break;
        }
        if (v->Machine != machine) return 0;
        seen |= BIT(v->Role);
    }
    return (seen & need) == need;
}

static int selectValid(unsigned current, unsigned def, unsigned lkg)
{
    return current && current <= 999 && def && def <= 999 && lkg <= 999;
}

static void setPrefix(unsigned set, char out[22])
{
    strcpy(out, "SYSTEM\\ControlSet000\\");
    out[17] = (char)('0' + set / 100);
    out[18] = (char)('0' + set / 10 % 10);
    out[19] = (char)('0' + set % 10);
}

/* The prefix is 21 characters plus its terminator. */
#define SET_PATH 22

static int fileState(unsigned kind)
{
    return kind == RDCUB_FILE || kind == RDCUB_KEEP_FILE || kind == RDCUB_GIVEBACK;
}

static int stateOversize(unsigned kind, const RDCUB_STATE *s)
{
    return (kind == RDCUB_VALUE || kind == RDCUB_INI) && s->Size > RDCUB_DATA;
}

static int stateValid(unsigned kind, const RDCUB_STATE *s)
{
    if (s->Present == RDCUB_ABSENT) return !s->Type && !s->Size;
    if (s->Present != RDCUB_PRESENT) return 0;
    if (kind == RDCUB_KEY) return !s->Type && !s->Size;
    if (fileState(kind)) return nonzero(s->Bytes);
    return s->Size <= RDCUB_DATA;
}

static unsigned stateBytes(unsigned kind, const RDCUB_STATE *s)
{
    if (!s->Present) return 0;
    return fileState(kind) ? (unsigned)sizeof(RDCUB_HASH) : s->Size;
}

static int stateSame(unsigned kind, const RDCUB_STATE *a, const RDCUB_STATE *b)
{
    return a->Present == b->Present && a->Type == b->Type && a->Size == b->Size &&
           !memcmp(a->Bytes, b->Bytes, stateBytes(kind, a));
}

static int targetSame(const RDCUB_TARGET *a, const RDCUB_TARGET *b)
{
    return a->Kind == b->Kind && same(a->Path, b->Path) && same(a->Name, b->Name);
}

static RDCUB_STATE number(unsigned type, unsigned n)
{
    RDCUB_STATE s;
    memset(&s, 0, sizeof(s));
    s.Present = RDCUB_PRESENT;
    s.Type = type;
    s.Size = type == RDCUB_BINARY ? 1 : 4;
    s.Bytes[0] = (unsigned char)n;
    s.Bytes[1] = (unsigned char)(n >> 8);
    s.Bytes[2] = (unsigned char)(n >> 16);
    s.Bytes[3] = (unsigned char)(n >> 24);
    return s;
}

/* NT templates and generated strings have native UTF-16LE bytes. */
static RDCUB_STATE stringValue(unsigned type, const char *text, int wide)
{
    RDCUB_STATE s;
    unsigned i;
    memset(&s, 0, sizeof(s));
    s.Present = RDCUB_PRESENT;
    s.Type = type;
    s.Size = ((unsigned)strlen(text) + 1) * (wide ? 2 : 1);
    for (i = 0; text[i]; ++i) s.Bytes[i * (wide ? 2 : 1)] = (unsigned char)text[i];
    return s;
}

static int guid(const char *s)
{
    unsigned i;
    if (!bounded(s, 39) || strlen(s) != 38 || s[0] != '{' || s[37] != '}') return 0;
    for (i = 1; i < 37; ++i)
        if (i == 9 || i == 14 || i == 19 || i == 24) {
            if (s[i] != '-') return 0;
        } else if (!hex((unsigned char)s[i])) return 0;
    return 1;
}

static int cleanString(const RDCUB_STATE *s, unsigned type, unsigned width)
{
    unsigned i, segment = 0;
    if (!s->Present || s->Type != type || s->Size < width || s->Size % width) return 0;
    for (i = 0; i < s->Size; i += width) {
        if ((width == 2 && s->Bytes[i + 1]) || s->Bytes[i] >= 127) return 0;
        if (!s->Bytes[i]) {
            if (type != RDCUB_MULTI) return i + width == s->Size && i != 0;
            if (!segment) return i != 0 && i + width == s->Size;
            segment = 0;
        } else {
            if (s->Bytes[i] < 32) return 0;
            ++segment;
        }
    }
    return 0;
}

static int driverFile(unsigned family, unsigned role, char out[RDCUB_PATH])
{
    const char *leaf;
    char host[13];
    switch (role) {
    case RDCUB_PROVIDER: leaf = "rdcuboot.sys"; break;
    case RDCUB_HOST: leaf = "wdmhost.sys"; break;
    case RDCUB_XHC: leaf = "rdcuxhci.sys"; break;
    case RDCUB_HELPER: leaf = "rdcuhlpr.sys"; break;
    case RDCUB_VXD: strcpy(out, "SYSTEM\\RDCUMSBV.VXD"); return family == RDCUB_W9X;
    default:
        if (!oldNt(family) || role < RDCUB_R_XHC || role > RDCUB_R_SER) return 0;
        strcpy(host, driverNames[role - RDCUB_R_XHC]);
        strcat(host, ".sys");
        leaf = host;
        break;
    }
    if (!(allowed(family) & BIT(role))) return 0;
    return joined(out, RDCUB_PATH, DRIVER_DIR, leaf);
}

static int driverRole(const char *s, size_t n)
{
    unsigned i;
    for (i = 0; i < sizeof(driverNames) / sizeof(driverNames[0]); ++i) {
        char name[RDCUB_NAME];
        if (n >= sizeof(name)) return 0;
        memcpy(name, s, n);
        name[n] = 0;
        if (same(name, driverNames[i])) return (int)(RDCUB_R_XHC + i);
    }
    return 0;
}

static int serviceName(const char *s, unsigned family)
{
    if (oldNt(family)) return same(s, "rdcuboot") || same(s, "WDMHOST");
    return same(s, "rdcuxhci") || same(s, "USBSTOR") || same(s, "usbhub") ||
        same(s, "usbhub20") || (family == RDCUB_NTX86 && same(s, "rdcuhlpr"));
}

static int cddbKey(const char *s)
{
    char raw[RDCUB_NAME], canonical[RDCUB_NAME];
    char *sep;
    if (strlen(s) >= sizeof(raw)) return 0;
    strcpy(raw, s);
    sep = strchr(raw, '#');
    if (!sep) return 0;
    *sep = '\\';
    return RdcubCddbId(raw, canonical) && same(s, canonical) &&
        (prefix(s, "PCI#VEN_") || prefix(s, "USB#") || prefix(s, "USBSTOR#"));
}

static int bindingPath(const char *s)
{
    char hardware[RDCUB_NAME];
    const char *instance;
    size_t len;
    if (!prefix(s, "Enum\\PCI\\VEN_")) return 0;
    s += strlen("Enum\\PCI\\");
    instance = strchr(s, '\\');
    if (!instance) return 0;
    len = (size_t)(instance - s);
    if (len >= sizeof(hardware)) return 0;
    memcpy(hardware, s, len);
    hardware[len] = 0;
    return component(hardware, 0) && component(instance + 1, 0);
}

static int infPath(const char *s)
{
    size_t len, i;
    const char *dot;
    if (!prefix(s, "INF\\")) return 0;
    s += strlen("INF\\");
    if (prefix(s, "OTHER\\")) s += strlen("OTHER\\");
    len = strlen(s);
    if (len <= 4 || !same(s + len - 4, ".INF") || *s == '.' || *s == ' ') return 0;
    for (i = 0; i < len; ++i)
        if ((unsigned char)s[i] < 32 || (unsigned char)s[i] > 126 ||
            strchr("<>:\"/\\|?*~", s[i])) return 0;
    dot = strchr(s, '.');
    if (dot - s == 3 && (prefix(s, "CON") || prefix(s, "NUL") ||
        prefix(s, "PRN") || prefix(s, "AUX"))) return 0;
    if (dot - s == 4 && (prefix(s, "COM") || prefix(s, "LPT")) &&
        s[3] >= '1' && s[3] <= '9') return 0;
    return s[dot - s - 1] != ' ';
}

static int installedFile(const char *s)
{
    return same(s, DRIVER_DIR "USBD.SYS") || same(s, DRIVER_DIR "HIDCLASS.SYS") ||
        same(s, DRIVER_DIR "HIDPARSE.SYS") || same(s, DRIVER_DIR "USBSTOR.SYS") ||
        same(s, DRIVER_DIR "USBHUB.SYS") || same(s, DRIVER_DIR "USBHUB20.SYS");
}

static int hostedTarget(const RDCUB_SOURCE *source, const char *key, const char *name, int isKey)
{
    const char *end;
    int role;
    if (same(key, DRIVERS)) return isKey;
    if (!prefix(key, DRIVERS "\\")) return 0;
    key += strlen(DRIVERS "\\");
    end = strchr(key, '\\');
    role = driverRole(key, end ? (size_t)(end - key) : strlen(key));
    if (!role || role == RDCUB_R_HID || !input(source, (unsigned)role)) return 0;
    if (!end) return isKey || same(name, "ImagePath") || same(name, "HardwareIds");
    if (same(end, "\\AddReg")) return isKey;
    return prefix(end, "\\AddReg\\") && component(end + strlen("\\AddReg\\"), 1) &&
        (isKey || !*name || component(name, 0));
}

static int ntTarget(const RDCUB_PLAN *p, const char *key, const char *name, int isKey)
{
    const char *tail;
    char service[RDCUB_NAME];
    size_t n;

    if (oldNt(p->Family)) {
        if (hostedTarget(&p->Source, key, name, isKey)) return 1;
        if (same(key, "Services\\rdcuboot\\Parameters"))
            return isKey || same(name, "RdcUsbLendKeyboard") ||
                same(name, "RdcUsbBootLateWaitS") || same(name, PENDING);
        if (same(key, "Services\\Kbdclass\\Parameters") ||
            same(key, "Services\\Mouclass\\Parameters"))
            return isKey || same(name, "ConnectMultiplePorts");
        if (same(key, "Services\\Kbdclass") || same(key, "Services\\Mouclass"))
            return isKey;
    } else if (prefix(key, CCDB)) {
        return cddbKey(key + strlen(CCDB)) &&
            (isKey || same(name, "Service") || same(name, "ClassGUID"));
    }
    if (!prefix(key, "Services\\")) return 0;
    key += strlen("Services\\");
    tail = strchr(key, '\\');
    n = tail ? (size_t)(tail - key) : strlen(key);
    if (!n || n >= sizeof(service)) return 0;
    memcpy(service, key, n);
    service[n] = 0;
    if (tail || !serviceName(service, p->Family)) return 0;
    if (isKey || same(name, "Start") || same(name, "Type") || same(name, "ErrorControl") ||
        same(name, "ImagePath") || same(name, "Group")) return 1;
    return oldNt(p->Family) ? same(service, "WDMHOST") &&
        (same(name, "BootQuietMs") || same(name, "BootWaitMs") ||
         same(name, "BootDiskWaitMs")) : same(name, "DependOnService");
}

static int targetValid(const RDCUB_PLAN *p, const RDCUB_TARGET *t, unsigned sourceRole)
{
    char path[RDCUB_PATH];
    int isKey = t->Kind == RDCUB_KEY;

    if (!bounded(t->Path, sizeof(t->Path)) || !bounded(t->Name, sizeof(t->Name))) return 0;
    if (t->Kind == RDCUB_FILE)
        return !t->Name[0] && driverFile(p->Family, sourceRole, path) && same(t->Path, path);
    if (sourceRole || (isKey && t->Name[0])) return 0;
    if (t->Kind == RDCUB_KEEP_FILE)
        return pnpNt(p->Family) && !t->Name[0] && installedFile(t->Path);
    if (p->Family == RDCUB_W9X) {
        if (t->Kind == RDCUB_INI) return same(t->Path, "SYSTEM.INI") && !t->Name[0];
        if (t->Kind == RDCUB_GIVEBACK) return !t->Name[0] && infPath(t->Path);
        if (!isKey && t->Kind != RDCUB_VALUE) return 0;
        if (same(t->Path, RDCUB_MSBV_KEY))
            return isKey || same(t->Name, "Start") || same(t->Name, "StaticVxD");
        return t->Kind == RDCUB_VALUE && bindingPath(t->Path) &&
            (same(t->Name, "Driver") || same(t->Name, "ConfigFlags"));
    }
    if (!isKey && t->Kind != RDCUB_VALUE) return 0;
    setPrefix(p->Current, path);
    if (!prefix(t->Path, path)) {
        setPrefix(p->Default, path);
        if (!prefix(t->Path, path)) return 0;
    }
    return ntTarget(p, t->Path + SET_PATH - 1, t->Name, isKey);
}

static int pendingTarget(const RDCUB_TARGET *t)
{
    return t->Kind == RDCUB_VALUE && prefix(t->Path, "SYSTEM\\ControlSet") &&
        strlen(t->Path) >= SET_PATH &&
        same(t->Path + SET_PATH - 1, "Services\\rdcuboot\\Parameters") &&
        same(t->Name, PENDING);
}

static unsigned phaseFor(const RDCUB_TARGET *t)
{
    if (t->Kind == RDCUB_FILE || t->Kind == RDCUB_KEEP_FILE) return 0;
    return pendingTarget(t) ? 2 : 1;
}

static int deny(RDCUB_DIAG *diag, unsigned reason, unsigned item, int result)
{
    if (diag) {
        diag->Reason = reason;
        diag->Item = item;
    }
    return result;
}

typedef struct {
    const RDCUB_OBSERVATION *Obs;
    RDCUB_PLAN *Plan;
    unsigned Error;
    RDCUB_U32 BackupBytes;
} BUILDER;

static int failed(BUILDER *b, unsigned why)
{
    b->Error = why;
    return 0;
}

static unsigned observe(RDCUB_READ read, const void *snapshot, const RDCUB_TARGET *target,
                        RDCUB_STATE *state)
{
    int status;
    memset(state, 0, sizeof(*state));
    status = read(snapshot, target, state);
    if (status < 0) return RDCUB_OWNERSHIP;
    if (stateOversize(target->Kind, state)) return RDCUB_LIMIT;
    return status && stateValid(target->Kind, state) ? RDCUB_REASON_NONE : RDCUB_OBSERVATION_BAD;
}

/* Retain exact-equal value/file observations as guarded operations.
 * Reconfirmation then covers them even if they did not need a write. */
static int emit(BUILDER *b, const RDCUB_TARGET *t, const RDCUB_STATE *newState, unsigned role)
{
    unsigned i;
    unsigned why;
    RDCUB_OP *op;

    if (newState && stateOversize(t->Kind, newState)) return failed(b, RDCUB_LIMIT);
    if (!targetValid(b->Plan, t, role) || (newState && !stateValid(t->Kind, newState)))
        return failed(b, RDCUB_OBSERVATION_BAD);
    for (i = 0; i < b->Plan->Count; ++i)
        if (targetSame(t, &b->Plan->Op[i].Target)) {
            if (t->Kind == RDCUB_KEY) return 1;
            return failed(b, RDCUB_DUPLICATE);
        }
    if (b->Plan->Count == RDCUB_MAX_OPS) return failed(b, RDCUB_LIMIT);
    op = &b->Plan->Op[b->Plan->Count];
    why = observe(b->Obs->Read, b->Obs->Snapshot, t, &op->Old);
    if (why) return failed(b, why);
    if (t->Kind == RDCUB_KEY && op->Old.Present) return 1;
    op->Target = *t;
    op->New = newState ? *newState : op->Old;
    op->SourceRole = role;
    t = &op->Target;
    if (t->Kind == RDCUB_FILE && op->Old.Present && op->Old.Size == op->New.Size &&
        !memcmp(op->Old.Bytes, op->New.Bytes, sizeof(RDCUB_HASH)))
        op->New.Type = op->Old.Type; /* Keep an already matching installed image in place. */
    if (t->Kind == RDCUB_GIVEBACK ||
        (t->Kind == RDCUB_FILE && op->Old.Present && !stateSame(t->Kind, &op->Old, &op->New))) {
        if (op->Old.Size > 0xffffffffu - b->BackupBytes) return failed(b, RDCUB_LIMIT);
        b->BackupBytes += op->Old.Size;
        op->Backup = b->Plan->Count + 1;
    }
    ++b->Plan->Count;
    return 1;
}

static int value(BUILDER *b, unsigned set, const char *key, const char *name,
                 const RDCUB_STATE *data)
{
    RDCUB_TARGET t;
    RDCUB_STATE present;
    char *p;

    memset(&t, 0, sizeof(t));
    memset(&present, 0, sizeof(present));
    present.Present = RDCUB_PRESENT;
    if (strlen(name) >= sizeof(t.Name)) return failed(b, RDCUB_LIMIT);
    if (set) setPrefix(set, t.Path);
    if (strlen(t.Path) + strlen(key) >= sizeof(t.Path)) return failed(b, RDCUB_LIMIT);
    strcat(t.Path, key);
    t.Kind = RDCUB_KEY;
    if (set) {
        /* Creation is top-down so reverse restore removes empty children
         * before their transaction-created parents. OS-owned roots exist. */
        for (p = t.Path + SET_PATH - 1; *p; ++p) {
            if (*p != '\\') continue;
            *p = 0;
            if (targetValid(b->Plan, &t, 0) && !emit(b, &t, &present, 0)) return 0;
            *p = '\\';
        }
    }
    if (targetValid(b->Plan, &t, 0) && !emit(b, &t, &present, 0)) return 0;
    t.Kind = RDCUB_VALUE;
    strcpy(t.Name, name);
    return emit(b, &t, data, 0);
}

static int dword(BUILDER *b, unsigned set, const char *key, const char *name, unsigned n)
{
    RDCUB_STATE s = number(RDCUB_DWORD, n);
    return value(b, set, key, name, &s);
}

static int textValue(BUILDER *b, unsigned set, const char *key, const char *name,
                     unsigned type, const char *data)
{
    RDCUB_STATE s = stringValue(type, data, set != 0);
    return value(b, set, key, name, &s);
}

static int copyFiles(BUILDER *b)
{
    unsigned role;
    for (role = 1; role <= RDCUB_R_KEYS; ++role) {
        RDCUB_TARGET t;
        RDCUB_STATE s;
        const RDCUB_INPUT *i = input(&b->Plan->Source, role);
        memset(&t, 0, sizeof(t));
        if (!i || !driverFile(b->Plan->Family, role, t.Path)) continue;
        t.Kind = RDCUB_FILE;
        memset(&s, 0, sizeof(s));
        s.Present = RDCUB_PRESENT;
        s.Type = 0x80u; /* Normal file attributes. */
        s.Size = i->Size;
        memcpy(s.Bytes, i->Actual, sizeof(RDCUB_HASH));
        if (!emit(b, &t, &s, role)) return 0;
    }
    return 1;
}

static int guardFile(BUILDER *b, unsigned kind, const char *path)
{
    RDCUB_TARGET t;
    RDCUB_STATE current;
    unsigned why;
    memset(&t, 0, sizeof(t));
    t.Kind = kind;
    strcpy(t.Path, path);
    if (!targetValid(b->Plan, &t, 0)) return failed(b, RDCUB_OBSERVATION_BAD);
    why = observe(b->Obs->Read, b->Obs->Snapshot, &t, &current);
    if (why == RDCUB_OWNERSHIP) return failed(b, why);
    if (why || !current.Present) return failed(b, RDCUB_DEPENDENCY);
    return emit(b, &t, &current, 0);
}

static int installedFiles(BUILDER *b)
{
    unsigned i;
    for (i = 0; i < b->Obs->ServiceCount; ++i) {
        const char *name = b->Obs->Services[i].Service;
        if (!bounded(name, RDCUB_NAME)) return failed(b, RDCUB_DEPENDENCY);
        if (same(name, "usbhub") && !guardFile(b, RDCUB_KEEP_FILE, DRIVER_DIR "USBHUB.SYS")) return 0;
        if (same(name, "usbhub20") && !guardFile(b, RDCUB_KEEP_FILE, DRIVER_DIR "USBHUB20.SYS")) return 0;
    }
    return guardFile(b, RDCUB_KEEP_FILE, DRIVER_DIR "USBD.SYS") &&
        guardFile(b, RDCUB_KEEP_FILE, DRIVER_DIR "HIDCLASS.SYS") &&
        guardFile(b, RDCUB_KEEP_FILE, DRIVER_DIR "HIDPARSE.SYS") &&
        guardFile(b, RDCUB_KEEP_FILE, DRIVER_DIR "USBSTOR.SYS");
}

static int nativeService(BUILDER *b, unsigned set, const char *service, const RDCUB_SERVICE *spec)
{
    char key[RDCUB_PATH], image[RDCUB_PATH];
    RDCUB_STATE error = number(RDCUB_DWORD, 1);
    strcpy(key, "Services\\");
    strcat(key, service);
    strcpy(image, IMAGE_DIR);
    strcat(image, service);
    strcat(image, ".sys");
    if (!dword(b, set, key, "Type", 1) ||
        !value(b, set, key, "ErrorControl", spec ? &spec->ErrorControl : &error) ||
        !textValue(b, set, key, "ImagePath", RDCUB_EXPAND, image)) return 0;
    if (spec) {
        if (!value(b, set, key, "Group", spec->Group.Present ? &spec->Group : 0) ||
            !value(b, set, key, "DependOnService",
                   spec->Dependencies.Present ? &spec->Dependencies : 0)) return 0;
    } else if (!textValue(b, set, key, "Group", RDCUB_SZ, "SCSI miniport")) return 0;
    return dword(b, set, key, "Start", 0);
}

static int rowValid(const RDCUB_ROW *r)
{
    return r->Target.Kind == RDCUB_VALUE && bounded(r->Target.Path, RDCUB_PATH) &&
        bounded(r->Target.Name, RDCUB_NAME) && stateValid(RDCUB_VALUE, &r->New);
}

static int hostedValue(const RDCUB_STATE *s)
{
    if (!s->Present) return 0;
    switch (s->Type) {
    case RDCUB_DWORD: return s->Size == 4;
    case RDCUB_BINARY: return s->Size != 0;
    case RDCUB_SZ:
    case RDCUB_EXPAND:
    case RDCUB_MULTI: return cleanString(s, s->Type, 2);
    }
    return 0;
}

static RDCUB_STATE hostedImage(unsigned role)
{
    char image[RDCUB_PATH];
    strcpy(image, IMAGE_DIR);
    strcat(image, driverNames[role - RDCUB_R_XHC]);
    strcat(image, ".sys");
    return stringValue(RDCUB_SZ, image, 1);
}

static int imageMatches(const RDCUB_STATE *row, const RDCUB_STATE *expected)
{
    unsigned i;
    if (row->Type != expected->Type || row->Size != expected->Size) return 0;
    for (i = 0; i < row->Size; ++i)
        if (upper(row->Bytes[i]) != upper(expected->Bytes[i])) return 0;
    return 1;
}

static int hostedRows(BUILDER *b, unsigned set)
{
    unsigned i, idMask = 0, imageMask = 0, role;
    const RDCUB_OBSERVATION *o = b->Obs;
    for (i = 0; i < o->RowCount; ++i) {
        const RDCUB_ROW *r = &o->Rows[i];
        const RDCUB_TARGET *t = &r->Target;
        if (stateOversize(t->Kind, &r->New)) return failed(b, RDCUB_LIMIT);
        if (!rowValid(r) || !hostedTarget(&b->Plan->Source, t->Path, t->Name, 0) ||
            !hostedValue(&r->New)) return failed(b, RDCUB_OBSERVATION_BAD);
        if (!strchr(t->Path + strlen(DRIVERS "\\"), '\\')) {
            const char *service = t->Path + strlen(DRIVERS "\\");
            role = (unsigned)driverRole(service, strlen(service));
            if (same(t->Name, "ImagePath")) {
                RDCUB_STATE expected = hostedImage(role);
                if (!imageMatches(&r->New, &expected)) return failed(b, RDCUB_OBSERVATION_BAD);
                if (imageMask & BIT(role)) return failed(b, RDCUB_DUPLICATE);
                imageMask |= BIT(role);
                continue;
            }
            if (r->New.Type != RDCUB_MULTI) return failed(b, RDCUB_OBSERVATION_BAD);
            idMask |= BIT(role);
        }
        if (!value(b, set, t->Path, t->Name, &r->New)) return 0;
    }
    for (role = RDCUB_R_XHC; role <= RDCUB_R_SER; ++role) {
        char key[RDCUB_PATH];
        RDCUB_STATE image;
        if (role == RDCUB_R_HID || !input(&b->Plan->Source, role)) continue;
        if (!(idMask & BIT(role))) return failed(b, RDCUB_DEPENDENCY);
        strcpy(key, DRIVERS "\\");
        strcat(key, driverNames[role - RDCUB_R_XHC]);
        image = hostedImage(role);
        if (!value(b, set, key, "ImagePath", &image)) return 0;
    }
    return 1;
}

static int oldNtPlan(BUILDER *b, unsigned set)
{
    return hostedRows(b, set) &&
        dword(b, set, "Services\\WDMHOST", "BootQuietMs", 4000) &&
        dword(b, set, "Services\\WDMHOST", "BootWaitMs", 10000) &&
        dword(b, set, "Services\\WDMHOST", "BootDiskWaitMs", BOOT_DISK_WAIT_MS) &&
        dword(b, set, "Services\\rdcuboot\\Parameters", "RdcUsbLendKeyboard", 1) &&
        dword(b, set, "Services\\rdcuboot\\Parameters", "RdcUsbBootLateWaitS", 300) &&
        dword(b, set, "Services\\Kbdclass\\Parameters", "ConnectMultiplePorts", 1) &&
        dword(b, set, "Services\\Mouclass\\Parameters", "ConnectMultiplePorts", 1) &&
        nativeService(b, set, "WDMHOST", 0) && nativeService(b, set, "rdcuboot", 0);
}

static int cddbPlan(BUILDER *b, unsigned set)
{
    unsigned i, seen = 0;
    for (i = 0; i < b->Obs->IdCount; ++i) {
        const RDCUB_CDDB *d = &b->Obs->Ids[i];
        char id[RDCUB_NAME], path[RDCUB_PATH];
        if (!bounded(d->Id, sizeof(d->Id)) || !bounded(d->Service, sizeof(d->Service)) ||
            !RdcubCddbId(d->Id, id) || !guid(d->ClassGuid)) return failed(b, RDCUB_OBSERVATION_BAD);
        switch (d->Kind) {
        case RDCUB_CD_CONTROLLER:
            if (!prefix(id, "PCI#VEN_")) return failed(b, RDCUB_ROUTE);
            break;
        case RDCUB_CD_ROOT:
            if (!same(id, hubIds[0])) return failed(b, RDCUB_ROUTE);
            break;
        case RDCUB_CD_HUB:
            if (!same(id, hubIds[1]) && !same(id, hubIds[2])) return failed(b, RDCUB_ROUTE);
            break;
        case RDCUB_CD_DISK:
            if (!prefix(id, "USB#") && !prefix(id, "USBSTOR#")) return failed(b, RDCUB_ROUTE);
            break;
        default: return failed(b, RDCUB_ROUTE);
        }
        if (d->Kind == RDCUB_CD_DISK ? !same(d->Service, "USBSTOR") :
            !same(d->Service, "rdcuxhci") || !same(d->ClassGuid, USB_CLASS))
            return failed(b, RDCUB_ROUTE);
        seen |= BIT(d->Kind);
        strcpy(path, CCDB);
        strcat(path, id);
        if (!textValue(b, set, path, "Service", RDCUB_SZ, d->Service) ||
            !textValue(b, set, path, "ClassGUID", RDCUB_SZ, d->ClassGuid)) return 0;
    }
    if ((seen & 22u) != 22u) return failed(b, RDCUB_ROUTE); /* Controller, root, storage. */
    return 1;
}

static int pnpPlan(BUILDER *b, unsigned set)
{
    unsigned i, seen = 0;
    unsigned need = b->Plan->Family == RDCUB_NTX86 ? 7u : 3u;
    for (i = 0; i < b->Obs->ServiceCount; ++i) {
        const RDCUB_SERVICE *s = &b->Obs->Services[i];
        if (stateOversize(RDCUB_VALUE, &s->Group) ||
            stateOversize(RDCUB_VALUE, &s->Dependencies) ||
            stateOversize(RDCUB_VALUE, &s->ErrorControl)) return failed(b, RDCUB_LIMIT);
        if (!bounded(s->Service, sizeof(s->Service)) || !serviceName(s->Service, b->Plan->Family) ||
            !stateValid(RDCUB_VALUE, &s->Group) || !stateValid(RDCUB_VALUE, &s->Dependencies) ||
            !stateValid(RDCUB_VALUE, &s->ErrorControl) ||
            (s->Group.Present && !cleanString(&s->Group, RDCUB_SZ, 2)) ||
            (s->Dependencies.Present && !cleanString(&s->Dependencies, RDCUB_MULTI, 2)) ||
            !s->ErrorControl.Present || s->ErrorControl.Type != RDCUB_DWORD ||
            s->ErrorControl.Size != 4 || s->ErrorControl.Bytes[0] > 3 ||
            s->ErrorControl.Bytes[1] || s->ErrorControl.Bytes[2] || s->ErrorControl.Bytes[3])
            return failed(b, RDCUB_DEPENDENCY);
        if (same(s->Service, "rdcuxhci")) seen |= 1u;
        if (same(s->Service, "USBSTOR")) seen |= 2u;
        if (same(s->Service, "rdcuhlpr")) seen |= 4u;
        if (!nativeService(b, set, s->Service, s)) return 0;
    }
    if ((seen & need) != need) return failed(b, RDCUB_DEPENDENCY);
    return cddbPlan(b, set);
}

static int iniSpace(unsigned char c)
{
    return c == ' ' || c == '\t';
}

static int iniWord(const unsigned char *a, const unsigned char *end, const char *wordText)
{
    while (*wordText && a != end && upper(*a) == upper((unsigned char)*wordText)) {
        ++a;
        ++wordText;
    }
    return !*wordText && a == end;
}

/* Move a sole owned [386Enh] device= entry to the static registry form.
 * Keep the entire original byte image in the journal. */
unsigned Rdcub9xIniLoads(RDCUB_STATE *s, int remove, int *foreign)
{
    unsigned at = 0, first = 0, last = 0, matches = 0;
    int section = 0;
    if (foreign) *foreign = 0;
    while (at < s->Size) {
        unsigned begin = at, end, eq, rhs;
        while (at < s->Size && s->Bytes[at] != '\n' && s->Bytes[at] != '\r') ++at;
        end = at;
        if (at < s->Size && s->Bytes[at] == '\r') ++at;
        if (at < s->Size && s->Bytes[at] == '\n') ++at;
        rhs = begin;
        while (rhs < end && iniSpace(s->Bytes[rhs])) ++rhs;
        while (end > rhs && iniSpace(s->Bytes[end - 1])) --end;
        if (rhs == end) continue;
        if (s->Bytes[rhs] == '[') {
            eq = rhs;
            while (eq < end && s->Bytes[eq] != ';') ++eq;
            while (eq > rhs && iniSpace(s->Bytes[eq - 1])) --eq;
            section = iniWord(s->Bytes + rhs, s->Bytes + eq, "[386Enh]");
            continue;
        }
        if (!section) continue;
        eq = rhs;
        while (eq < end && s->Bytes[eq] != '=') ++eq;
        if (eq == end) continue;
        rhs = eq + 1;
        while (eq > begin && iniSpace(s->Bytes[eq - 1])) --eq;
        while (begin < eq && iniSpace(s->Bytes[begin])) ++begin;
        if (!iniWord(s->Bytes + begin, s->Bytes + eq, "device")) continue;
        while (rhs < end && iniSpace(s->Bytes[rhs])) ++rhs;
        if (!iniWord(s->Bytes + rhs, s->Bytes + end, "RDCUMSBV.VXD") &&
            !iniWord(s->Bytes + rhs, s->Bytes + end, "SYSTEM\\RDCUMSBV.VXD")) {
            /* An alternate spelling can still load the VxD. Only the
             * canonical forms have an unambiguous installed file. */
            if (foreign && rhs < end && s->Bytes[rhs] != ';')
                for (eq = rhs; eq + 8 <= end && s->Bytes[eq] != ';'; ++eq)
                    if (iniWord(s->Bytes + eq, s->Bytes + eq + 8, "RDCUMSBV"))
                        *foreign = 1;
            continue;
        }
        ++matches;
        first = begin;
        while (first && s->Bytes[first - 1] != '\r' && s->Bytes[first - 1] != '\n') --first;
        last = at;
    }
    if (remove && matches == 1) {
        memmove(s->Bytes + first, s->Bytes + last, s->Size - last);
        s->Size -= last - first;
    }
    return matches;
}

static int w9xPlan(BUILDER *b)
{
    unsigned i;
    RDCUB_TARGET t;
    RDCUB_STATE ini;
    RDCUB_STATE start = number(RDCUB_BINARY, 0);
    unsigned why;

    memset(&t, 0, sizeof(t));
    t.Kind = RDCUB_INI;
    strcpy(t.Path, "SYSTEM.INI");
    why = observe(b->Obs->Read, b->Obs->Snapshot, &t, &ini);
    if (why) return failed(b, why);
    if (b->Obs->OwnedIniLoad > 1 ||
        Rdcub9xIniLoads(&ini, b->Obs->OwnedIniLoad != 0, 0) != b->Obs->OwnedIniLoad)
        return failed(b, RDCUB_OBSERVATION_BAD);
    if (!emit(b, &t, &ini, 0)) return 0;
    for (i = 0; i < b->Obs->RowCount; ++i) {
        const RDCUB_ROW *r = &b->Obs->Rows[i];
        if (r->Target.Kind == RDCUB_GIVEBACK) {
            if (!bounded(r->Target.Path, RDCUB_PATH) || !infPath(r->Target.Path) ||
                r->Target.Name[0] || r->New.Present || !stateValid(RDCUB_VALUE, &r->New))
                return failed(b, RDCUB_OBSERVATION_BAD);
            if (!guardFile(b, RDCUB_GIVEBACK, r->Target.Path)) return 0;
            continue;
        }
        if (stateOversize(r->Target.Kind, &r->New)) return failed(b, RDCUB_LIMIT);
        if (!rowValid(r) || !bindingPath(r->Target.Path) ||
            !(same(r->Target.Name, "Driver") ?
                (!r->New.Present || cleanString(&r->New, RDCUB_SZ, 1)) :
                same(r->Target.Name, "ConfigFlags") && r->New.Present &&
                r->New.Size == 4 && r->New.Type == RDCUB_DWORD))
            return failed(b, RDCUB_OBSERVATION_BAD);
        if (!emit(b, &r->Target, &r->New, 0)) return 0;
    }
    return textValue(b, 0, RDCUB_MSBV_KEY, "StaticVxD", RDCUB_SZ, "RDCUMSBV.VXD") &&
        value(b, 0, RDCUB_MSBV_KEY, "Start", &start);
}

static int sourceSame(const RDCUB_SOURCE *a, const RDCUB_SOURCE *b)
{
    unsigned i;
    if (a->Family != b->Family || a->Count != b->Count || a->Version != b->Version ||
        a->Proof != b->Proof) return 0;
    for (i = 0; i < a->Count; ++i) {
        const RDCUB_INPUT *x = &a->Input[i], *y = input(b, x->Role);
        if (!y || x->Size != y->Size || x->Machine != y->Machine ||
            memcmp(x->Actual, y->Actual, sizeof(RDCUB_HASH))) return 0;
    }
    return 1;
}

static int sameRecipe(const RDCUB_PLAN *now, const RDCUB_PLAN *old)
{
    unsigned i, j, n = 0;
    /* Windows can renumber a disk and advance LastKnownGood on restart.
     * The disk hash and the two sets whose targets are compared still matter. */
    if (now->Family != old->Family || now->Os != old->Os || now->Width != old->Width ||
        now->Controller != old->Controller || now->Current != old->Current ||
        now->Default != old->Default || strcmp(now->ControllerId, old->ControllerId) ||
        memcmp(now->Volume, old->Volume, sizeof(RDCUB_HASH)) ||
        memcmp(now->Disk, old->Disk, sizeof(RDCUB_HASH)) ||
        memcmp(now->PathIdentity, old->PathIdentity, sizeof(RDCUB_HASH)) ||
        memcmp(now->Evidence, old->Evidence, sizeof(RDCUB_HASH)) ||
        !sourceSame(&now->Source, &old->Source)) return 0;
    for (i = 0; i < now->Count; ++i) {
        const RDCUB_OP *a = &now->Op[i];
        if (a->Target.Kind == RDCUB_KEY) return 0;
        if (a->Target.Kind == RDCUB_FILE) {
            if (!a->Old.Present || a->Old.Size != a->New.Size ||
                memcmp(a->Old.Bytes, a->New.Bytes, sizeof(RDCUB_HASH))) return 0;
        } else if (!stateSame(a->Target.Kind, &a->Old, &a->New)) return 0;
        for (j = 0; j < old->Count; ++j) {
            const RDCUB_OP *b = &old->Op[j];
            if (targetSame(&a->Target, &b->Target) &&
                (stateSame(a->Target.Kind, &a->New, &b->New) ||
                 (a->Target.Kind == RDCUB_FILE && a->New.Size == b->New.Size &&
                  !memcmp(a->New.Bytes, b->New.Bytes, sizeof(RDCUB_HASH))))) break;
        }
        if (j == old->Count) return 0;
    }
    for (j = 0; j < old->Count; ++j)
        if (old->Op[j].Target.Kind != RDCUB_KEY) ++n;
    return n == now->Count;
}

static int planValid(const RDCUB_PLAN *p);
static int progressValid(unsigned count, const RDCUB_PROGRESS *p);
static size_t planSize(const RDCUB_PLAN *p);
static int whole(const RDCUB_JOURNAL *j);

int RdcubPlan(const RDCUB_OBSERVATION *o, const RDCUB_JOURNAL *existing,
              RDCUB_PLAN *p, RDCUB_DIAG *diag)
{
    unsigned family, i, n = 0, why = RDCUB_REASON_NONE;
    size_t size = 0;
    BUILDER b;
    RDCUB_STATE absent;
    const RDCUB_SOURCE *source = 0;
    if (!p) return deny(diag, RDCUB_OBSERVATION_BAD, 0, RDCUB_REFUSED);
    memset(p, 0, sizeof(*p));
    if (!o) return deny(diag, RDCUB_OBSERVATION_BAD, 0, RDCUB_REFUSED);
    family = RdcubFamily(o->Os, o->Width);
    if (!family || o->W9x != (unsigned)(family == RDCUB_W9X))
        return deny(diag, RDCUB_FAMILY, 0, RDCUB_REFUSED);
    if (!o->JournalKnown || (existing && (!whole(existing) ||
        (existing->Progress.Phase != RDCUB_COMMITTED &&
         existing->Progress.Phase != RDCUB_CLOSED))))
        return deny(diag, RDCUB_TRANSACTION, 0, RDCUB_REFUSED);
    if (existing && existing->Progress.Phase == RDCUB_CLOSED) {
        if (existing->Plan.Os != o->Os || existing->Plan.Width != o->Width ||
            memcmp(existing->Plan.Volume, o->Volume, sizeof(RDCUB_HASH)))
            return deny(diag, RDCUB_TRANSACTION, 0, RDCUB_REFUSED);
        existing = 0;
    }
    if (!o->Running || !o->SafeTarget || !nonzero(o->Volume)) why = RDCUB_TARGET_UNSAFE;
    else if (!o->DiskKnown || !nonzero(o->Disk) || !identity(o->DiskId)) why = RDCUB_DISK;
    else if (!o->ControllerKnown || !nonzero(o->PathIdentity) || !identity(o->ControllerId) || !o->Eligible ||
             (o->Eligible > 1 && !o->Explicit)) why = RDCUB_CONTROLLER;
    else if (o->Controller < RDCUB_XHCI || o->Controller > RDCUB_OHCI ||
             (pnpNt(family) && o->Controller != RDCUB_XHCI) ||
             (family == RDCUB_W9X && o->Controller != RDCUB_XHCI &&
              (!o->Explicit || !o->GroupComplete))) why = RDCUB_ROUTE;
    else if (!o->OwnershipKnown || o->Foreign || o->UpgradeGuard ||
             (family == RDCUB_W9X && (!o->NusbCoherent || o->ForeignStaticLoad))) why = RDCUB_OWNERSHIP;
    else if (family != RDCUB_W9X && !o->Admin) why = RDCUB_PRIVILEGE;
    else if (family != RDCUB_W9X && (!o->SelectKnown || !selectValid(o->Current, o->Default, o->LastKnownGood)))
        why = RDCUB_SELECT;
    else if (!o->Read || o->BootAbsent > 1) why = RDCUB_OBSERVATION_BAD;
    else if (o->SourceCount > RDCUB_MAX_INPUTS || o->RowCount > RDCUB_MAX_ROWS ||
             o->ServiceCount > 5 || o->IdCount > RDCUB_MAX_ROWS) why = RDCUB_LIMIT;
    else if ((o->SourceCount && !o->Sources) || (o->RowCount && !o->Rows) ||
             (o->ServiceCount && !o->Services) || (o->IdCount && !o->Ids) ||
             (pnpNt(family) ? o->RowCount != 0 : o->ServiceCount || o->IdCount)) why = RDCUB_OBSERVATION_BAD;
    if (why) return deny(diag, why, 0, RDCUB_REFUSED);

    for (i = 0; i < o->SourceCount; ++i) {
        if (o->Sources[i].Family == family) {
            source = &o->Sources[i];
            ++n;
        }
    }
    if (n == 1 && source->Count > RDCUB_MAX_INPUTS)
        return deny(diag, RDCUB_LIMIT, 0, RDCUB_REFUSED);
    if (n != 1 || !sourceValid(source, family, o->Controller))
        return deny(diag, RDCUB_SOURCE_BAD, 0, RDCUB_REFUSED);

    if (!nonzero(o->Evidence) || (family == RDCUB_W9X && !o->StaticLoadKnown))
        return deny(diag, RDCUB_OBSERVATION_BAD, 0, RDCUB_REFUSED);

    p->Source.Family = source->Family;
    p->Source.Version = source->Version;
    p->Source.Proof = source->Proof;
    for (i = 1; i <= RDCUB_R_KEYS; ++i) {
        const RDCUB_INPUT *v = input(source, i);
        if (v) p->Source.Input[p->Source.Count++] = *v;
    }
    p->Family = family;
    p->Os = o->Os;
    p->Width = o->Width;
    p->Controller = o->Controller;
    p->BootAbsent = o->BootAbsent;
    p->Restart = 1;
    memcpy(p->Volume, o->Volume, sizeof(RDCUB_HASH));
    memcpy(p->Disk, o->Disk, sizeof(RDCUB_HASH));
    memcpy(p->PathIdentity, o->PathIdentity, sizeof(RDCUB_HASH));
    memcpy(p->Evidence, o->Evidence, sizeof(RDCUB_HASH));
    strcpy(p->DiskId, o->DiskId);
    strcpy(p->ControllerId, o->ControllerId);
    if (family != RDCUB_W9X) {
        p->Current = o->Current;
        p->Default = o->Default;
        p->LastKnownGood = o->LastKnownGood;
    }
    b.Obs = o;
    b.Plan = p;
    b.Error = RDCUB_REASON_NONE;
    b.BackupBytes = 0;
    memset(&absent, 0, sizeof(absent));
    if (copyFiles(&b)) {
        if (family == RDCUB_W9X) w9xPlan(&b);
        else if (oldNt(family)) {
            if (oldNtPlan(&b, p->Current) &&
                (p->Current == p->Default || oldNtPlan(&b, p->Default)) &&
                value(&b, p->Current, "Services\\rdcuboot\\Parameters", PENDING, &absent) &&
                p->Current != p->Default)
                value(&b, p->Default, "Services\\rdcuboot\\Parameters", PENDING, &absent);
        } else if (installedFiles(&b) && pnpPlan(&b, p->Current) && p->Current != p->Default)
            pnpPlan(&b, p->Default);
    }
    if (!b.Error && !planValid(p)) b.Error = RDCUB_OBSERVATION_BAD;
    if (!b.Error) {
        size = planSize(p);
        if (size > RDCUB_MAX_WIRE - JOURNAL_OVERHEAD) b.Error = RDCUB_LIMIT;
    }
    if (!b.Error && existing) {
        if (sameRecipe(p, &existing->Plan)) {
            p->Count = p->Restart = 0;
            return deny(diag, RDCUB_REASON_NONE, 0, RDCUB_OK);
        }
        b.Error = RDCUB_CHANGED;
    }
    if (!b.Error && (!o->BackupAvailable || b.BackupBytes > o->BackupFree ||
        size + JOURNAL_OVERHEAD > o->BackupFree - b.BackupBytes)) b.Error = RDCUB_SPACE;
    if (b.Error) {
        i = p->Count;
        p->Count = p->Restart = 0;
        return deny(diag, b.Error, i, RDCUB_REFUSED);
    }
    return deny(diag, RDCUB_REASON_NONE, 0, RDCUB_OK);
}

static int opValid(const RDCUB_PLAN *p, unsigned index)
{
    const RDCUB_OP *o = &p->Op[index];
    const RDCUB_TARGET *t = &o->Target;
    if (!targetValid(p, t, o->SourceRole) || !stateValid(t->Kind, &o->Old) ||
        !stateValid(t->Kind, &o->New)) return 0;
    if (t->Kind == RDCUB_FILE) {
        const RDCUB_INPUT *i = input(&p->Source, o->SourceRole);
        unsigned expected = o->Old.Present && !stateSame(t->Kind, &o->Old, &o->New) ? index + 1 : 0;
        return i && o->Backup == expected && o->New.Present &&
            (o->New.Type == 0x80u || stateSame(t->Kind, &o->Old, &o->New)) &&
            o->New.Size == i->Size && !memcmp(o->New.Bytes, i->Actual, sizeof(RDCUB_HASH));
    }
    if (t->Kind == RDCUB_GIVEBACK || t->Kind == RDCUB_KEEP_FILE)
        return o->Old.Present && stateSame(t->Kind, &o->Old, &o->New) &&
            o->Backup == (t->Kind == RDCUB_GIVEBACK ? index + 1 : 0);
    if (o->Backup) return 0;
    if (t->Kind == RDCUB_KEY) return !o->Old.Present && o->New.Present;
    if (t->Kind == RDCUB_INI) {
        RDCUB_STATE changed;
        if (stateSame(t->Kind, &o->Old, &o->New)) return 1;
        changed = o->Old;
        return changed.Present && Rdcub9xIniLoads(&changed, 1, 0) == 1 &&
            stateSame(t->Kind, &changed, &o->New);
    }
    if (pendingTarget(t)) return !o->New.Present;
    if (p->Family == RDCUB_W9X) {
        if (same(t->Path, RDCUB_MSBV_KEY)) {
            RDCUB_STATE expected = same(t->Name, "Start") ?
                number(RDCUB_BINARY, 0) : stringValue(RDCUB_SZ, "RDCUMSBV.VXD", 0);
            return stateSame(t->Kind, &expected, &o->New);
        }
        if (same(t->Name, "Driver")) return !o->New.Present || cleanString(&o->New, RDCUB_SZ, 1);
        return o->New.Present && o->New.Type == RDCUB_DWORD && o->New.Size == 4;
    }
    if (hostedTarget(&p->Source, t->Path + SET_PATH - 1, t->Name, 0)) {
        const char *service = t->Path + SET_PATH - 1 + strlen(DRIVERS "\\");
        if (!strchr(service, '\\')) {
            if (same(t->Name, "ImagePath")) {
                unsigned role = (unsigned)driverRole(service, strlen(service));
                RDCUB_STATE expected = hostedImage(role);
                return stateSame(t->Kind, &expected, &o->New);
            }
            return cleanString(&o->New, RDCUB_MULTI, 2);
        }
        return hostedValue(&o->New);
    }
    if (same(t->Name, "Start") || same(t->Name, "Type") ||
        same(t->Name, "ConnectMultiplePorts") || same(t->Name, "BootQuietMs") ||
        same(t->Name, "BootWaitMs") || same(t->Name, "BootDiskWaitMs") ||
        same(t->Name, "RdcUsbLendKeyboard") || same(t->Name, "RdcUsbBootLateWaitS")) {
        unsigned n = 1;
        RDCUB_STATE expected;
        if (same(t->Name, "Start")) n = 0;
        else if (same(t->Name, "BootQuietMs")) n = 4000;
        else if (same(t->Name, "BootWaitMs")) n = 10000;
        else if (same(t->Name, "BootDiskWaitMs")) n = BOOT_DISK_WAIT_MS;
        else if (same(t->Name, "RdcUsbBootLateWaitS")) n = 300;
        expected = number(RDCUB_DWORD, n);
        return stateSame(t->Kind, &expected, &o->New);
    }
    if (same(t->Name, "ImagePath")) {
        char image[RDCUB_PATH];
        const char *service = t->Path + SET_PATH - 1 + strlen("Services\\");
        RDCUB_STATE expected;
        strcpy(image, IMAGE_DIR);
        strcat(image, service);
        strcat(image, ".sys");
        expected = stringValue(RDCUB_EXPAND, image, 1);
        return stateSame(t->Kind, &expected, &o->New);
    }
    if (same(t->Name, "ErrorControl"))
        return o->New.Present && o->New.Type == RDCUB_DWORD && o->New.Size == 4 &&
            o->New.Bytes[0] <= (oldNt(p->Family) ? 1u : 3u) &&
            (!oldNt(p->Family) || o->New.Bytes[0] == 1) &&
            !o->New.Bytes[1] && !o->New.Bytes[2] && !o->New.Bytes[3];
    if (same(t->Name, "DependOnService"))
        return !o->New.Present || stateSame(t->Kind, &o->Old, &o->New) ||
            cleanString(&o->New, RDCUB_MULTI, 2);
    if (same(t->Name, "Group") && oldNt(p->Family)) {
        RDCUB_STATE expected = stringValue(RDCUB_SZ, "SCSI miniport", 1);
        return stateSame(t->Kind, &expected, &o->New);
    }
    if (same(t->Name, "Group") &&
        (!o->New.Present || stateSame(t->Kind, &o->Old, &o->New))) return 1;
    return cleanString(&o->New, RDCUB_SZ, 2);
}

static int hasTarget(const RDCUB_PLAN *p, unsigned kind, unsigned set,
                     const char *key, const char *name)
{
    RDCUB_TARGET t;
    unsigned i;
    memset(&t, 0, sizeof(t));
    t.Kind = kind;
    if (set) setPrefix(set, t.Path);
    strcat(t.Path, key);
    strcpy(t.Name, name);
    for (i = 0; i < p->Count; ++i)
        if (targetSame(&t, &p->Op[i].Target)) return 1;
    return 0;
}

static int requiredService(const RDCUB_PLAN *p, unsigned set, const char *key)
{
    return hasTarget(p, RDCUB_VALUE, set, key, "Start") &&
        hasTarget(p, RDCUB_VALUE, set, key, "Type") &&
        hasTarget(p, RDCUB_VALUE, set, key, "ErrorControl") &&
        hasTarget(p, RDCUB_VALUE, set, key, "ImagePath") &&
        hasTarget(p, RDCUB_VALUE, set, key, "Group") &&
        (oldNt(p->Family) || hasTarget(p, RDCUB_VALUE, set, key, "DependOnService"));
}

static int requiredRecipe(const RDCUB_PLAN *p, unsigned set)
{
    if (p->Family == RDCUB_W9X)
        return hasTarget(p, RDCUB_INI, 0, "SYSTEM.INI", "") &&
            hasTarget(p, RDCUB_VALUE, 0, RDCUB_MSBV_KEY, "StaticVxD") &&
            hasTarget(p, RDCUB_VALUE, 0, RDCUB_MSBV_KEY, "Start");
    if (oldNt(p->Family))
        return requiredService(p, set, "Services\\rdcuboot") &&
            requiredService(p, set, "Services\\WDMHOST") &&
            hasTarget(p, RDCUB_VALUE, set, "Services\\WDMHOST", "BootQuietMs") &&
            hasTarget(p, RDCUB_VALUE, set, "Services\\WDMHOST", "BootWaitMs") &&
            hasTarget(p, RDCUB_VALUE, set, "Services\\WDMHOST", "BootDiskWaitMs") &&
            hasTarget(p, RDCUB_VALUE, set, "Services\\rdcuboot\\Parameters", PENDING);
    return requiredService(p, set, "Services\\rdcuxhci") &&
        requiredService(p, set, "Services\\USBSTOR") &&
        hasTarget(p, RDCUB_VALUE, set, CCDB "USB#RDCUXHCI_ROOT_HUB", "Service") &&
        (p->Family != RDCUB_NTX86 || requiredService(p, set, "Services\\rdcuhlpr")) &&
        (!hasTarget(p, RDCUB_KEEP_FILE, 0, DRIVER_DIR "USBHUB.SYS", "") ||
         requiredService(p, set, "Services\\usbhub")) &&
        (!hasTarget(p, RDCUB_KEEP_FILE, 0, DRIVER_DIR "USBHUB20.SYS", "") ||
         requiredService(p, set, "Services\\usbhub20"));
}

static int planValid(const RDCUB_PLAN *p)
{
    unsigned i, j, phase = 0, files = 0;
    if (!p || !p->Family || p->Family != RdcubFamily(p->Os, p->Width) ||
        !p->Count || p->Count > RDCUB_MAX_OPS || p->BootAbsent > 1 || p->Restart != 1 ||
        (p->Family == RDCUB_W9X ? (p->Current || p->Default || p->LastKnownGood) :
         !selectValid(p->Current, p->Default, p->LastKnownGood)) ||
        p->Controller < RDCUB_XHCI || p->Controller > RDCUB_OHCI ||
        (pnpNt(p->Family) && p->Controller != RDCUB_XHCI) ||
        !nonzero(p->Volume) || !nonzero(p->Disk) || !nonzero(p->PathIdentity) ||
        !nonzero(p->Evidence) || !identity(p->DiskId) || !identity(p->ControllerId) ||
        !sourceValid(&p->Source, p->Family, p->Controller)) return 0;
    for (i = 0; i < p->Count; ++i) {
        const RDCUB_OP *o = &p->Op[i];
        if (!opValid(p, i) || phaseFor(&o->Target) < phase) return 0;
        phase = phaseFor(&o->Target);
        if (o->SourceRole) files |= BIT(o->SourceRole);
        for (j = 0; j < i; ++j) {
            const RDCUB_TARGET *earlier = &p->Op[j].Target;
            size_t len = strlen(o->Target.Path);
            size_t previous = strlen(earlier->Path);
            if (targetSame(&o->Target, earlier) ||
                (o->Target.Kind == RDCUB_KEY && prefix(earlier->Path, o->Target.Path) &&
                 (earlier->Path[len] == '\\' || !earlier->Path[len]))) return 0;
            if (earlier->Kind == RDCUB_KEY && o->Old.Present && prefix(o->Target.Path, earlier->Path) &&
                (o->Target.Path[previous] == '\\' || !o->Target.Path[previous])) return 0;
        }
    }
    for (i = 0; i < p->Source.Count; ++i) {
        unsigned role = p->Source.Input[i].Role;
        char path[RDCUB_PATH];
        if (i && role <= p->Source.Input[i - 1].Role) return 0;
        if (driverFile(p->Family, role, path) && !(files & BIT(role))) return 0;
    }
    return phase == (oldNt(p->Family) ? 2u : 1u) && requiredRecipe(p, p->Current) &&
        (p->Current == p->Default || requiredRecipe(p, p->Default));
}

/* SHA-256 (FIPS 180-4), from the installer's rdcu_inst_core.c. */
static const RDCUB_U32 shaConstants[64] = {
    0x428a2f98UL, 0x71374491UL, 0xb5c0fbcfUL, 0xe9b5dba5UL, 0x3956c25bUL,
    0x59f111f1UL, 0x923f82a4UL, 0xab1c5ed5UL, 0xd807aa98UL, 0x12835b01UL,
    0x243185beUL, 0x550c7dc3UL, 0x72be5d74UL, 0x80deb1feUL, 0x9bdc06a7UL,
    0xc19bf174UL, 0xe49b69c1UL, 0xefbe4786UL, 0x0fc19dc6UL, 0x240ca1ccUL,
    0x2de92c6fUL, 0x4a7484aaUL, 0x5cb0a9dcUL, 0x76f988daUL, 0x983e5152UL,
    0xa831c66dUL, 0xb00327c8UL, 0xbf597fc7UL, 0xc6e00bf3UL, 0xd5a79147UL,
    0x06ca6351UL, 0x14292967UL, 0x27b70a85UL, 0x2e1b2138UL, 0x4d2c6dfcUL,
    0x53380d13UL, 0x650a7354UL, 0x766a0abbUL, 0x81c2c92eUL, 0x92722c85UL,
    0xa2bfe8a1UL, 0xa81a664bUL, 0xc24b8b70UL, 0xc76c51a3UL, 0xd192e819UL,
    0xd6990624UL, 0xf40e3585UL, 0x106aa070UL, 0x19a4c116UL, 0x1e376c08UL,
    0x2748774cUL, 0x34b0bcb5UL, 0x391c0cb3UL, 0x4ed8aa4aUL, 0x5b9cca4fUL,
    0x682e6ff3UL, 0x748f82eeUL, 0x78a5636fUL, 0x84c87814UL, 0x8cc70208UL,
    0x90befffaUL, 0xa4506cebUL, 0xbef9a3f7UL, 0xc67178f2UL
};

#define BC_ROR(x, n) ((((x) >> (n)) | ((x) << (32 - (n)))) & 0xFFFFFFFFUL)

static void shaBlock(RDCUB_U32 *h, const unsigned char *p)
{
    RDCUB_U32 w[64];
    RDCUB_U32 a, b, c, d, e, f, g, k, t1, t2;
    int i;

    for (i = 0; i < 16; i++) {
        w[i] = ((RDCUB_U32)p[4 * i] << 24) | ((RDCUB_U32)p[4 * i + 1] << 16) |
               ((RDCUB_U32)p[4 * i + 2] << 8) | (RDCUB_U32)p[4 * i + 3];
    }
    for (i = 16; i < 64; i++) {
        RDCUB_U32 s0 = BC_ROR(w[i - 15], 7) ^ BC_ROR(w[i - 15], 18) ^
                      (w[i - 15] >> 3);
        RDCUB_U32 s1 = BC_ROR(w[i - 2], 17) ^ BC_ROR(w[i - 2], 19) ^
                      (w[i - 2] >> 10);
        w[i] = (w[i - 16] + s0 + w[i - 7] + s1) & 0xFFFFFFFFUL;
    }
    a = h[0]; b = h[1]; c = h[2]; d = h[3];
    e = h[4]; f = h[5]; g = h[6]; k = h[7];
    for (i = 0; i < 64; i++) {
        t1 = (k + (BC_ROR(e, 6) ^ BC_ROR(e, 11) ^ BC_ROR(e, 25)) +
              ((e & f) ^ (~e & g)) + shaConstants[i] + w[i]) & 0xFFFFFFFFUL;
        t2 = ((BC_ROR(a, 2) ^ BC_ROR(a, 13) ^ BC_ROR(a, 22)) +
              ((a & b) ^ (a & c) ^ (b & c))) & 0xFFFFFFFFUL;
        k = g; g = f; f = e;
        e = (d + t1) & 0xFFFFFFFFUL;
        d = c; c = b; b = a;
        a = (t1 + t2) & 0xFFFFFFFFUL;
    }
    h[0] = (h[0] + a) & 0xFFFFFFFFUL; h[1] = (h[1] + b) & 0xFFFFFFFFUL;
    h[2] = (h[2] + c) & 0xFFFFFFFFUL; h[3] = (h[3] + d) & 0xFFFFFFFFUL;
    h[4] = (h[4] + e) & 0xFFFFFFFFUL; h[5] = (h[5] + f) & 0xFFFFFFFFUL;
    h[6] = (h[6] + g) & 0xFFFFFFFFUL; h[7] = (h[7] + k) & 0xFFFFFFFFUL;
}

void RdcubSha256(const unsigned char *data, size_t len, RDCUB_HASH out)
{
    RDCUB_U32 h[8];
    unsigned char tail[128];
    size_t full = len - len % 64;
    size_t rest = len - full;
    size_t i;
    size_t n;
    RDCUB_U32 bitsLo = (RDCUB_U32)((len << 3) & 0xFFFFFFFFUL);
    RDCUB_U32 bitsHi = (RDCUB_U32)((len >> 29) & 0xFFFFFFFFUL);

    h[0] = 0x6a09e667UL; h[1] = 0xbb67ae85UL; h[2] = 0x3c6ef372UL;
    h[3] = 0xa54ff53aUL; h[4] = 0x510e527fUL; h[5] = 0x9b05688cUL;
    h[6] = 0x1f83d9abUL; h[7] = 0x5be0cd19UL;
    for (i = 0; i < full; i += 64) {
        shaBlock(h, data + i);
    }
    memset(tail, 0, sizeof(tail));
    if (rest > 0) {
        memcpy(tail, data + full, rest);
    }
    tail[rest] = 0x80;
    n = rest + 1 + 8 <= 64 ? 64 : 128;
    tail[n - 8] = (unsigned char)(bitsHi >> 24);
    tail[n - 7] = (unsigned char)(bitsHi >> 16);
    tail[n - 6] = (unsigned char)(bitsHi >> 8);
    tail[n - 5] = (unsigned char)bitsHi;
    tail[n - 4] = (unsigned char)(bitsLo >> 24);
    tail[n - 3] = (unsigned char)(bitsLo >> 16);
    tail[n - 2] = (unsigned char)(bitsLo >> 8);
    tail[n - 1] = (unsigned char)bitsLo;
    shaBlock(h, tail);
    if (n == 128) {
        shaBlock(h, tail + 64);
    }
    for (i = 0; i < 32; ++i)
        out[i] = (unsigned char)(h[i / 4] >> (24 - 8 * (i % 4)));
}

/* Lengths, flags and integers are u32 LE. Strings are byte count followed
 * by ASCII bytes without NUL. File states use exactly 32 payload bytes. */
typedef struct {
    unsigned char *Out;
    const unsigned char *In;
    size_t At, Limit;
    int Bad;
} WIRE;

static void bytes(WIRE *w, void *data, size_t size)
{
    if (w->Bad || size > w->Limit - w->At) {
        w->Bad = 1;
        return;
    }
    if (w->In) memcpy(data, w->In + w->At, size);
    else if (w->Out) memcpy(w->Out + w->At, data, size);
    w->At += size;
}

static void word(WIRE *w, unsigned *value)
{
    unsigned char b[4];
    unsigned i;
    if (!w->In)
        for (i = 0; i < 4; ++i) b[i] = (unsigned char)(*value >> (i * 8));
    bytes(w, b, sizeof(b));
    if (w->In && !w->Bad)
        *value = (unsigned)b[0] | (unsigned)b[1] << 8 |
                 (unsigned)b[2] << 16 | (unsigned)b[3] << 24;
}

static void wireString(WIRE *w, char *s, unsigned cap)
{
    unsigned len = w->In ? 0 : (unsigned)strlen(s);
    unsigned i;
    word(w, &len);
    if (w->Bad || len >= cap) {
        w->Bad = 1;
        return;
    }
    bytes(w, s, len);
    if (w->In && !w->Bad) {
        s[len] = 0;
        for (i = 0; i < len; ++i)
            if ((unsigned char)s[i] < 32 || (unsigned char)s[i] > 126) w->Bad = 1;
    }
}

static void wireState(WIRE *w, unsigned kind, RDCUB_STATE *s)
{
    unsigned n;
    word(w, &s->Present);
    word(w, &s->Type);
    word(w, &s->Size);
    n = stateBytes(kind, s);
    if (n > sizeof(s->Bytes)) w->Bad = 1;
    else bytes(w, s->Bytes, n);
}

static void wirePlan(WIRE *w, RDCUB_PLAN *p)
{
    unsigned i;
    word(w, &p->Os);
    word(w, &p->Family);
    word(w, &p->Width);
    word(w, &p->Controller);
    word(w, &p->Current);
    word(w, &p->Default);
    word(w, &p->LastKnownGood);
    word(w, &p->Count);
    word(w, &p->BootAbsent);
    word(w, &p->Restart);
    bytes(w, p->Volume, sizeof(RDCUB_HASH));
    bytes(w, p->Disk, sizeof(RDCUB_HASH));
    bytes(w, p->PathIdentity, sizeof(RDCUB_HASH));
    bytes(w, p->Evidence, sizeof(RDCUB_HASH));
    wireString(w, p->DiskId, RDCUB_NAME);
    wireString(w, p->ControllerId, RDCUB_NAME);
    word(w, &p->Source.Family);
    word(w, &p->Source.Version);
    word(w, &p->Source.Count);
    word(w, &p->Source.Proof);
    if (p->Count > RDCUB_MAX_OPS || p->Source.Count > RDCUB_MAX_INPUTS) {
        w->Bad = 1;
        return;
    }
    for (i = 0; i < p->Source.Count && !w->Bad; ++i) {
        RDCUB_INPUT *s = &p->Source.Input[i];
        word(w, &s->Role);
        wireString(w, s->Path, RDCUB_PATH);
        word(w, &s->Size);
        bytes(w, s->Expected, sizeof(RDCUB_HASH));
        bytes(w, s->Actual, sizeof(RDCUB_HASH));
        word(w, &s->Machine);
    }
    for (i = 0; i < p->Count && !w->Bad; ++i) {
        RDCUB_OP *o = &p->Op[i];
        word(w, &o->Target.Kind);
        wireString(w, o->Target.Path, RDCUB_PATH);
        wireString(w, o->Target.Name, RDCUB_NAME);
        wireState(w, o->Target.Kind, &o->Old);
        wireState(w, o->Target.Kind, &o->New);
        word(w, &o->SourceRole);
        word(w, &o->Backup);
    }
}

/* Encoding and sizing share the decoder's layout. The codec only mutates
 * objects when In is set, including through the casts on its write path. */
static size_t planSize(const RDCUB_PLAN *p)
{
    WIRE w;
    memset(&w, 0, sizeof(w));
    w.Limit = RDCUB_MAX_WIRE;
    wirePlan(&w, (RDCUB_PLAN *)p);
    return w.Bad ? RDCUB_MAX_WIRE + 1u : w.At;
}

int RdcubPlanHash(const RDCUB_PLAN *p, unsigned char *scratch, size_t cap, RDCUB_HASH hash)
{
    WIRE w;
    if (!scratch || !hash || !planValid(p)) return 0;
    memset(&w, 0, sizeof(w));
    w.Out = scratch;
    w.Limit = cap < RDCUB_MAX_WIRE - JOURNAL_OVERHEAD ? cap : RDCUB_MAX_WIRE - JOURNAL_OVERHEAD;
    wirePlan(&w, (RDCUB_PLAN *)p);
    if (w.Bad) return 0;
    RdcubSha256(scratch, w.At, hash);
    return 1;
}

static int progressValid(unsigned count, const RDCUB_PROGRESS *p)
{
    if (!p || !count || count > RDCUB_MAX_OPS || p->Remaining > count || p->Intent > 1) return 0;
    switch (p->Phase) {
    case RDCUB_READY: return !p->Remaining && !p->Intent;
    case RDCUB_APPLY: return (p->Remaining || p->Intent) && (!p->Intent || p->Remaining < count);
    case RDCUB_COMMITTED: return p->Remaining == count && !p->Intent;
    case RDCUB_UNDO: return !p->Intent || p->Remaining != 0;
    case RDCUB_CLOSED: return !p->Remaining && !p->Intent;
    }
    return 0;
}

static void wireProgress(WIRE *w, RDCUB_PROGRESS *p)
{
    word(w, &p->Phase);
    word(w, &p->Remaining);
    word(w, &p->Intent);
}

int RdcubJournalBegin(const RDCUB_PLAN *p, const RDCUB_HASH transaction,
                      unsigned char *scratch, size_t cap, RDCUB_JOURNAL *j)
{
    RDCUB_HASH hash;
    if (!j || !transaction || !nonzero(transaction) ||
        !RdcubPlanHash(p, scratch, cap, hash)) return 0;
    if (p != &j->Plan) j->Plan = *p;
    memcpy(j->Transaction, transaction, sizeof(RDCUB_HASH));
    memcpy(j->PlanHash, hash, sizeof(RDCUB_HASH));
    j->Progress.Phase = RDCUB_READY;
    j->Progress.Remaining = j->Progress.Intent = 0;
    return 1;
}

size_t RdcubJournalPack(const RDCUB_JOURNAL *j, unsigned char *out, size_t cap)
{
    char magic[] = "RDCUBRST";
    unsigned version = RDCUB_VERSION;
    WIRE w;
    size_t start;
    RDCUB_HASH hash;
    if (!j || !out || !nonzero(j->Transaction) || !planValid(&j->Plan) ||
        !progressValid(j->Plan.Count, &j->Progress)) return 0;
    memset(&w, 0, sizeof(w));
    w.Out = out;
    w.Limit = cap < RDCUB_MAX_WIRE ? cap : RDCUB_MAX_WIRE;
    bytes(&w, magic, 8);
    word(&w, &version);
    bytes(&w, (void *)j->Transaction, sizeof(RDCUB_HASH));
    wireProgress(&w, (RDCUB_PROGRESS *)&j->Progress);
    start = w.At;
    wirePlan(&w, (RDCUB_PLAN *)&j->Plan);
    if (w.Bad) return 0;
    RdcubSha256(out + start, w.At - start, hash);
    if (memcmp(j->PlanHash, hash, sizeof(hash))) return 0;
    bytes(&w, hash, sizeof(hash));
    if (w.Bad) return 0;
    RdcubSha256(out, w.At, hash);
    bytes(&w, hash, sizeof(hash));
    return w.Bad ? 0 : w.At;
}

int RdcubJournalUnpack(const unsigned char *in, size_t size, RDCUB_JOURNAL *j)
{
    WIRE w;
    char magic[8];
    unsigned version = 0;
    size_t start, end;
    RDCUB_HASH hash;
    if (!j) return 0;
    memset(j, 0, sizeof(*j));
    if (!in || size < JOURNAL_OVERHEAD || size > RDCUB_MAX_WIRE) return 0;
    RdcubSha256(in, size - sizeof(hash), hash);
    if (memcmp(hash, in + size - sizeof(hash), sizeof(hash))) return 0;
    memset(&w, 0, sizeof(w));
    w.In = in;
    w.Limit = size - sizeof(hash);
    bytes(&w, magic, sizeof(magic));
    word(&w, &version);
    if (w.Bad || memcmp(magic, "RDCUBRST", sizeof(magic)) || version != RDCUB_VERSION) return 0;
    bytes(&w, j->Transaction, sizeof(RDCUB_HASH));
    wireProgress(&w, &j->Progress);
    start = w.At;
    wirePlan(&w, &j->Plan);
    end = w.At;
    bytes(&w, j->PlanHash, sizeof(RDCUB_HASH));
    if (!w.Bad && w.At == w.Limit && nonzero(j->Transaction) &&
        progressValid(j->Plan.Count, &j->Progress) && planValid(&j->Plan)) {
        RdcubSha256(in + start, end - start, hash);
        if (!memcmp(hash, j->PlanHash, sizeof(hash))) return 1;
    }
    j->Plan.Count = 0;
    return 0;
}

int RdcubJournalStep(unsigned count, const RDCUB_PROGRESS *p, unsigned event,
                     unsigned index, unsigned evidence, RDCUB_PROGRESS *out)
{
    RDCUB_PROGRESS next;
    unsigned both = RDCUB_FILE_DURABLE | RDCUB_MIRROR_DURABLE;
    unsigned apply = both | RDCUB_PRECONDITIONS | RDCUB_BACKUP_DURABLE;
    unsigned verified = both | RDCUB_ITEM_VERIFIED;

    if (!out || !progressValid(count, p)) return 0;
    next = *p;
    switch (event) {
    case RDCUB_APPLY_INTENT:
        if ((p->Phase != RDCUB_READY && p->Phase != RDCUB_APPLY) || p->Intent ||
            p->Remaining >= count || index != p->Remaining || (evidence & apply) != apply) return 0;
        next.Phase = RDCUB_APPLY;
        next.Intent = 1;
        break;
    case RDCUB_APPLY_WRITE:
        if (p->Phase != RDCUB_APPLY || !p->Intent || index != p->Remaining ||
            (evidence & apply) != apply) return 0;
        break;
    case RDCUB_APPLY_PROGRESS:
        if (p->Phase != RDCUB_APPLY || !p->Intent || index != p->Remaining ||
            (evidence & (apply | verified)) != (apply | verified)) return 0;
        ++next.Remaining;
        next.Intent = 0;
        break;
    case RDCUB_COMMIT:
        if (p->Phase != RDCUB_APPLY || p->Intent || p->Remaining != count ||
            index != NO_INDEX || (evidence & both) != both) return 0;
        next.Phase = RDCUB_COMMITTED;
        break;
    case RDCUB_BEGIN_UNDO:
        if (p->Phase == RDCUB_UNDO || p->Phase == RDCUB_CLOSED ||
            index != NO_INDEX || (evidence & both) != both) return 0;
        next.Phase = RDCUB_UNDO;
        /* A durable apply intent might already have reached its target. */
        next.Remaining += p->Intent;
        next.Intent = 0;
        break;
    case RDCUB_UNDO_INTENT:
        if (p->Phase != RDCUB_UNDO || p->Intent || !p->Remaining ||
            index != p->Remaining - 1 || (evidence & both) != both) return 0;
        next.Intent = 1;
        break;
    case RDCUB_UNDO_WRITE:
    case RDCUB_UNDO_PROGRESS:
        if (p->Phase != RDCUB_UNDO || !p->Intent || index != p->Remaining - 1 ||
            (evidence & verified) != verified) return 0;
        if (event == RDCUB_UNDO_WRITE) {
            if (!(evidence & RDCUB_BACKUP_DURABLE)) return 0;
        } else {
            --next.Remaining;
            next.Intent = 0;
        }
        break;
    case RDCUB_CLOSE:
        if (p->Phase != RDCUB_UNDO || p->Remaining || index != NO_INDEX ||
            (evidence & verified) != verified) return 0;
        next.Phase = RDCUB_CLOSED;
        break;
    case RDCUB_REMOVE_MIRROR:
        if (p->Phase != RDCUB_CLOSED || index != NO_INDEX ||
            !(evidence & RDCUB_FILE_DURABLE)) return 0;
        break;
    default: return 0;
    }
    *out = next;
    return 1;
}

static int progressSame(const RDCUB_PROGRESS *a, const RDCUB_PROGRESS *b)
{
    return a->Phase == b->Phase && a->Remaining == b->Remaining && a->Intent == b->Intent;
}

static int successor(unsigned count, const RDCUB_PROGRESS *old, const RDCUB_PROGRESS *newState)
{
    unsigned event;
    RDCUB_PROGRESS next;
    for (event = RDCUB_APPLY_INTENT; event <= RDCUB_CLOSE; ++event) {
        unsigned index = NO_INDEX;
        if (event <= RDCUB_APPLY_PROGRESS) index = old->Remaining;
        else if (event >= RDCUB_UNDO_INTENT && event <= RDCUB_UNDO_PROGRESS && old->Remaining)
            index = old->Remaining - 1;
        if (RdcubJournalStep(count, old, event, index, 31u, &next) &&
            progressSame(&next, newState)) return 1;
    }
    return 0;
}

static int whole(const RDCUB_JOURNAL *j)
{
    return j && nonzero(j->Transaction) && nonzero(j->PlanHash) &&
        planValid(&j->Plan) && progressValid(j->Plan.Count, &j->Progress);
}

int RdcubRestorePlan(const RDCUB_JOURNAL *file, const RDCUB_JOURNAL *mirror,
                     const RDCUB_HASH volume, unsigned os, unsigned width,
                     int alternateBoot, RDCUB_READ read, const void *snapshot,
                     RDCUB_RESTORE *r, RDCUB_DIAG *diag)
{
    const RDCUB_JOURNAL *j;
    unsigned i;
    if (!r) return deny(diag, RDCUB_COPIES, 0, RDCUB_REFUSED);
    memset(r, 0, sizeof(*r));
    if (!whole(file)) file = 0;
    if (!whole(mirror)) mirror = 0;
    j = file ? file : mirror;
    if (!j || !volume || !read || os != j->Plan.Os || width != j->Plan.Width ||
        memcmp(volume, j->Plan.Volume, sizeof(RDCUB_HASH)))
        return deny(diag, RDCUB_COPIES, 0, RDCUB_REFUSED);
    if (file && mirror) {
        if (memcmp(file->Transaction, mirror->Transaction, sizeof(RDCUB_HASH)) ||
            memcmp(file->PlanHash, mirror->PlanHash, sizeof(RDCUB_HASH)))
            return deny(diag, RDCUB_COPIES, 0, RDCUB_REFUSED);
        if (!progressSame(&file->Progress, &mirror->Progress)) {
            if (successor(j->Plan.Count, &mirror->Progress, &file->Progress)) j = mirror;
            else if (!successor(j->Plan.Count, &file->Progress, &mirror->Progress))
                return deny(diag, RDCUB_COPIES, 0, RDCUB_REFUSED);
        }
    }
    if (!alternateBoot && j->Progress.Phase != RDCUB_CLOSED)
        return deny(diag, RDCUB_LIVE, 0, RDCUB_REFUSED);
    r->Copy = j == file ? RDCUB_COPY_FILE : RDCUB_COPY_MIRROR;
    i = j->Progress.Remaining + (j->Progress.Phase == RDCUB_APPLY ? j->Progress.Intent : 0);
    r->Count = i;
    while (i) {
        RDCUB_STATE current;
        const RDCUB_OP *o = &j->Plan.Op[--i];
        unsigned why = observe(read, snapshot, &o->Target, &current);
        if (!why && stateSame(o->Target.Kind, &current, &o->Old))
            r->Action[i] = RDCUB_UNDO_ALREADY_OLD;
        else if (!why && stateSame(o->Target.Kind, &current, &o->New))
            r->Action[i] = RDCUB_UNDO_WRITE_OLD;
        else {
            r->Action[i] = RDCUB_UNDO_CONFLICT;
            r->Conflict = i + 1;
            return deny(diag, why ? why : RDCUB_OWNERSHIP, i, RDCUB_RECOVERY);
        }
    }
    return deny(diag, RDCUB_REASON_NONE, 0, RDCUB_OK);
}
