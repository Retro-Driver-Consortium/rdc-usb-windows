/*
 * Installed-system boot conversion plans, design record 0002 section 9.8.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <string.h>
#include "../bootconv/rdcubcp.h"

static unsigned checks, failures;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; \
    printf("FAIL line %d: %s (reason %u, item %u, OS %u, width %u, 9x %u, family %u)\n", \
           __LINE__, #x, diag.Reason, diag.Item, obs.Os, obs.Width, obs.W9x, \
           RdcubFamily(obs.Os, obs.Width)); } } while (0)

static RDCUB_OBSERVATION obs;
static RDCUB_PLAN plan;
static RDCUB_JOURNAL journal;
static RDCUB_SOURCE sources[RDCUB_MAX_INPUTS];
static RDCUB_SERVICE services[5];
static RDCUB_CDDB ids[4];
static RDCUB_ROW rows[RDCUB_MAX_ROWS];
static RDCUB_DIAG diag;
static RDCUB_JOURNAL decoded;
static RDCUB_RESTORE restore;
static unsigned char scratch[RDCUB_MAX_WIRE];
static unsigned char packed[RDCUB_MAX_WIRE + 1u];
static const RDCUB_HASH transaction = {9};
static unsigned readMode;
static const char usbClass[] = "{36FC9E60-C465-11CF-8056-444553540000}";

static int snapshot(const void *data, const RDCUB_TARGET *t, RDCUB_STATE *s)
{
    unsigned i;
    const RDCUB_JOURNAL *j = (const RDCUB_JOURNAL *)data;
    if (j) {
        for (i = 0; i < j->Plan.Count; ++i) {
            const RDCUB_OP *op = &j->Plan.Op[i];
            if (op->Target.Kind == t->Kind && !strcmp(op->Target.Path, t->Path) &&
                !strcmp(op->Target.Name, t->Name)) {
                *s = op->New;
                if (readMode == 8 && t->Kind == RDCUB_FILE) s->Type = 0x20u;
                if (readMode == 12 && t->Kind == RDCUB_KEEP_FILE &&
                    !strcmp(t->Path, "System32\\drivers\\USBSTOR.SYS")) ++s->Bytes[0];
                return 1;
            }
        }
        if (t->Kind == RDCUB_KEY) s->Present = 1;
        return 1;
    }
    if (!strcmp(t->Name, "Start") && t->Kind == RDCUB_VALUE) {
        if (readMode == 1) return 0;
        if (readMode == 2) return -1;
        s->Present = 1;
        s->Type = 0xfedcba98u;
        s->Size = readMode == 3 ? RDCUB_DATA + 1 : RDCUB_DATA;
        s->Bytes[RDCUB_DATA - 1] = 0xde;
    }
    if (t->Kind == RDCUB_KEY) {
        const char *svc = strstr(t->Path, "\\Services\\");
        if ((svc && !strchr(svc + strlen("\\Services\\"), '\\')) ||
            !strcmp(t->Path, "System\\CurrentControlSet\\Services\\VxD\\RDCUMSBV") ||
            readMode == 10)
            s->Present = 1;
    }
    if (t->Kind == RDCUB_FILE && (readMode == 4 || readMode == 5)) {
        s->Present = 1;
        s->Type = 1;
        s->Size = readMode == 4 ? 123 :
            strstr(t->Path, "rdcuxhci") ? 0xffffff00u : 0x200u;
        s->Bytes[0] = 0x55;
    }
    if (t->Kind == RDCUB_KEEP_FILE || t->Kind == RDCUB_GIVEBACK) {
        if (readMode == 6) return 0;
        s->Present = 1;
        s->Type = 0x80u;
        s->Size = 64;
        s->Bytes[0] = 0x12;
    }
    if (t->Kind == RDCUB_INI && readMode == 7) {
        static const char ini[] = "[386Enh]\r\n device = SYSTEM\\rdcumsbv.vxd\r\nother=x\r\n";
        s->Present = 1;
        s->Type = 0x20u;
        s->Size = sizeof(ini) - 1;
        memcpy(s->Bytes, ini, s->Size);
    }
    if (t->Kind == RDCUB_INI && readMode == 9) s->Size = RDCUB_DATA + 1;
    if (t->Kind == RDCUB_INI && readMode == 11) {
        static const char ini[] = "[386Enh]\r\ndevice=RDCUMSBV.VXD\r\ndevice=SYSTEM\\RDCUMSBV.VXD\r\n";
        s->Present = 1;
        s->Size = sizeof(ini) - 1;
        memcpy(s->Bytes, ini, s->Size);
    }
    if (t->Kind == RDCUB_VALUE && readMode == 10 && strstr(t->Path, "\\AddReg\\")) {
        s->Present = 1;
        s->Type = RDCUB_BINARY;
        s->Size = RDCUB_DATA;
        s->Bytes[RDCUB_DATA - 1] = 0x45;
    }
    if (t->Kind == RDCUB_VALUE && strstr(t->Path, "\\USBSTOR")) {
        const char *value = 0;
        unsigned i;
        if (!strcmp(t->Name, "Group")) {
            value = "SCSI miniport";
            s->Type = RDCUB_SZ;
        } else if (!strcmp(t->Name, "DependOnService")) {
            value = "usbhub";
            s->Type = RDCUB_MULTI;
        }
        if (value) {
            s->Present = 1;
            s->Size = 2 * ((unsigned)strlen(value) + (s->Type == RDCUB_MULTI ? 2 : 1));
            for (i = 0; value[i]; ++i) s->Bytes[2 * i] = (unsigned char)value[i];
        }
    }
    return 1;
}

static void source(unsigned family)
{
    unsigned role;
    memset(sources, 0, sizeof(sources));
    sources[0].Family = family;
    sources[0].Version = RDCUB_VERSION;
    sources[0].Proof = 255;
    for (role = 1; role <= RDCUB_R_KEYS; ++role) {
        RDCUB_INPUT *v;
        char path[RDCUB_PATH];
        if (!RdcubSourcePath(family, role, path)) continue;
        v = &sources[0].Input[sources[0].Count++];
        strcpy(v->Path, path);
        v->Role = role;
        v->Expected[0] = v->Actual[0] = (unsigned char)role;
        v->Size = 64;
        if (role == RDCUB_WORKER || role == RDCUB_XHC || role == RDCUB_FRONT ||
            role == RDCUB_HELPER || role == RDCUB_PROVIDER || role == RDCUB_HOST ||
            role == RDCUB_VXD || (role >= RDCUB_R_XHC && role < RDCUB_R_KEYS))
            v->Machine = family == RDCUB_NTX64 &&
                (role == RDCUB_WORKER || role == RDCUB_XHC) ? RDCUB_AMD64 : RDCUB_X86;
    }
}

static void service(unsigned index, const char *name)
{
    RDCUB_SERVICE *s = &services[index];
    strcpy(s->Service, name);
    s->ErrorControl.Present = 1;
    s->ErrorControl.Type = RDCUB_DWORD;
    s->ErrorControl.Size = 4;
    s->ErrorControl.Bytes[0] = 1;
}

static void id(unsigned index, unsigned kind, const char *name, const char *svc)
{
    ids[index].Kind = kind;
    strcpy(ids[index].Id, name);
    strcpy(ids[index].Service, svc);
    strcpy(ids[index].ClassGuid, usbClass);
}

static void hosted(unsigned index, const char *serviceName)
{
    RDCUB_ROW *r = &rows[index];
    r->Target.Kind = RDCUB_VALUE;
    strcpy(r->Target.Path, "Services\\WDMHOST\\Drivers\\");
    strcat(r->Target.Path, serviceName);
    strcpy(r->Target.Name, "HardwareIds");
    r->New.Present = 1;
    r->New.Type = RDCUB_MULTI;
    r->New.Size = 6;
    r->New.Bytes[0] = 'x';
}

static void fixture(unsigned os, unsigned width)
{
    unsigned family = RdcubFamily(os, width);
    memset(&obs, 0, sizeof(obs));
    memset(services, 0, sizeof(services));
    memset(ids, 0, sizeof(ids));
    memset(rows, 0, sizeof(rows));
    readMode = 0;
    obs.Os = os;
    obs.Width = width;
    obs.W9x = family == RDCUB_W9X;
    obs.Running = obs.SafeTarget = obs.DiskKnown = obs.ControllerKnown = 1;
    obs.Eligible = obs.OwnershipKnown = obs.Admin = obs.SelectKnown = 1;
    obs.NusbCoherent = obs.StaticLoadKnown = obs.BootAbsent = 1;
    obs.JournalKnown = obs.BackupAvailable = 1;
    obs.Current = 1;
    obs.Default = 2;
    obs.LastKnownGood = 3;
    obs.BackupFree = 1000000;
    obs.Controller = RDCUB_XHCI;
    obs.Volume[0] = 1;
    obs.Disk[0] = 2;
    obs.PathIdentity[0] = 3;
    obs.Evidence[0] = 4;
    strcpy(obs.DiskId, "test disk");
    strcpy(obs.ControllerId, "00:02.0");
    obs.Read = snapshot;
    obs.Sources = sources;
    obs.SourceCount = 1;
    source(family);
    if (family <= RDCUB_NT4) {
        hosted(0, "rdcuxhci");
        hosted(1, "rdcuehci");
        hosted(2, "rdcuhdu");
        hosted(3, "rdcumsc");
        hosted(4, "rdcuser");
        obs.Rows = rows;
        obs.RowCount = 5;
    } else if (family != RDCUB_W9X) {
        service(0, "rdcuxhci");
        service(1, "USBSTOR");
        service(2, "usbhub");
        if (width == RDCUB_X86) service(3, "rdcuhlpr");
        obs.Services = services;
        obs.ServiceCount = width == RDCUB_X86 ? 4 : 3;
        id(0, RDCUB_CD_CONTROLLER, "pci\\ven_1234&dev_5678", "rdcuxhci");
        id(1, RDCUB_CD_ROOT, "usb\\rdcuxhci_root_hub", "rdcuxhci");
        id(2, RDCUB_CD_HUB, "usb\\rdcuxhci_hub30", "rdcuxhci");
        id(3, RDCUB_CD_DISK, "usb\\class_08&subclass_06&prot_50", "USBSTOR");
        obs.Ids = ids;
        obs.IdCount = 4;
    }
}

static const RDCUB_OP *find(unsigned kind, const char *path, const char *name)
{
    unsigned i;
    for (i = 0; i < plan.Count; ++i) {
        const RDCUB_OP *o = &plan.Op[i];
        if (o->Target.Kind == kind && !strcmp(o->Target.Path, path) &&
            !strcmp(o->Target.Name, name)) return o;
    }
    return 0;
}

static int checkNumber(const char *path, const char *name, unsigned type, unsigned size, unsigned number)
{
    const RDCUB_OP *o = find(RDCUB_VALUE, path, name);
    return o && o->New.Present && o->New.Type == type && o->New.Size == size &&
        o->New.Bytes[0] == (number & 255u) && o->New.Bytes[1] == ((number >> 8) & 255u) &&
        !o->New.Bytes[2] && !o->New.Bytes[3];
}

static int wideText(const RDCUB_STATE *s, unsigned type, const char *text)
{
    unsigned i, size = (unsigned)strlen(text) + 1;
    if (!s->Present || s->Type != type ||
        s->Size != 2 * (size + (type == RDCUB_MULTI ? 1 : 0))) return 0;
    for (i = 0; i < size; ++i)
        if (s->Bytes[2 * i] != (unsigned char)text[i] || s->Bytes[2 * i + 1]) return 0;
    return type != RDCUB_MULTI || (!s->Bytes[2 * size] && !s->Bytes[2 * size + 1]);
}

static void wideState(RDCUB_STATE *s, unsigned type, const char *text)
{
    unsigned i;
    memset(s, 0, sizeof(*s));
    s->Present = 1;
    s->Type = type;
    s->Size = 2 * ((unsigned)strlen(text) + (type == RDCUB_MULTI ? 2 : 1));
    for (i = 0; text[i]; ++i) s->Bytes[2 * i] = (unsigned char)text[i];
}

static void families(void)
{
    static const unsigned expected[] = {
        RDCUB_NT31, RDCUB_NT35, RDCUB_NT35, RDCUB_NT4,
        RDCUB_NTX86, RDCUB_NTX86, RDCUB_NTX86, RDCUB_W9X, RDCUB_W9X
    };
    unsigned os, c, i;
    for (os = RDCUB_OS_NT31; os <= RDCUB_OS_ME; ++os) {
        fixture(os, RDCUB_X86);
        CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
        CHECK(plan.Family == expected[os - 1] && plan.Count && plan.Restart);
        CHECK(plan.Op[0].Target.Kind == RDCUB_FILE);
        for (i = 0; i < plan.Count; ++i)
            CHECK(!strstr(plan.Op[i].Target.Path, "ControlSet003"));
    }
    for (os = RDCUB_OS_XP; os <= RDCUB_OS_2003; ++os) {
        fixture(os, RDCUB_AMD64);
        CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
        CHECK(plan.Family == RDCUB_NTX64 && !find(RDCUB_FILE, "System32\\drivers\\rdcuhlpr.sys", ""));
        CHECK(find(RDCUB_FILE, "System32\\drivers\\rdcuxhci.sys", "") != 0);
    }
    for (c = RDCUB_XHCI; c <= RDCUB_OHCI; ++c) {
        fixture(RDCUB_OS_NT31, RDCUB_X86);
        obs.Controller = c;
        CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    }
    CHECK(RdcubFamily(RDCUB_OS_W2K, RDCUB_AMD64) == 0);
    CHECK(RdcubFamily(RDCUB_OS_98SE, RDCUB_AMD64) == 0);
    CHECK(RdcubFamily(RDCUB_OS_NT4, 3) == 0);
    CHECK(RdcubFamily(0, RDCUB_X86) == 0);
    CHECK(RdcubFamily(10, RDCUB_AMD64) == 0);
}

static void recipes(void)
{
    const RDCUB_OP *o;
    char norm[RDCUB_NAME], path[RDCUB_PATH];
    unsigned i, pending = 0;
    fixture(RDCUB_OS_NT4, RDCUB_X86);
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    CHECK(!strcmp(RdcubFamilyFolder(RDCUB_NT4), "BOOT/CONVERT/NT"));
    CHECK(RdcubSourcePath(RDCUB_NT4, RDCUB_R_MSC, path) && !strcmp(path, "RDCUMSC"));
    CHECK(find(RDCUB_FILE, "System32\\drivers\\wdmhost.sys", "") != 0);
    CHECK(find(RDCUB_FILE, "System32\\drivers\\rdcumsc.sys", "") != 0);
    CHECK(find(RDCUB_VALUE, "SYSTEM\\ControlSet001\\Services\\WDMHOST\\Drivers\\rdcumsc", "ImagePath") != 0);
    CHECK(!find(RDCUB_VALUE, "SYSTEM\\ControlSet001\\Services\\rdcumsc", "Start"));
    for (i = 0; i < plan.Count; ++i)
        if (!strcmp(plan.Op[i].Target.Name, "RdcUsbBootKeysPending")) ++pending;
    CHECK(pending == 2 && !plan.Op[plan.Count - 1].New.Present &&
          !strcmp(plan.Op[plan.Count - 2].Target.Name, "RdcUsbBootKeysPending"));
    CHECK(checkNumber("SYSTEM\\ControlSet001\\Services\\WDMHOST", "BootQuietMs", RDCUB_DWORD, 4, 4000));
    CHECK(checkNumber("SYSTEM\\ControlSet002\\Services\\WDMHOST", "BootWaitMs", RDCUB_DWORD, 4, 10000));
    CHECK(checkNumber("SYSTEM\\ControlSet002\\Services\\rdcuboot\\Parameters", "RdcUsbBootLateWaitS", RDCUB_DWORD, 4, 300));
    CHECK(checkNumber("SYSTEM\\ControlSet001\\Services\\rdcuboot\\Parameters", "RdcUsbLendKeyboard", RDCUB_DWORD, 4, 1));
    CHECK(checkNumber("SYSTEM\\ControlSet001\\Services\\Kbdclass\\Parameters", "ConnectMultiplePorts", RDCUB_DWORD, 4, 1));
    CHECK(checkNumber("SYSTEM\\ControlSet002\\Services\\Mouclass\\Parameters", "ConnectMultiplePorts", RDCUB_DWORD, 4, 1));
    CHECK(!find(RDCUB_VALUE, "SYSTEM\\ControlSet001\\Services\\Atdisk", "Start"));
    fixture(RDCUB_OS_XP, RDCUB_X86);
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    CHECK(!find(RDCUB_FILE, "System32\\drivers\\rdcuboot.sys", ""));
    CHECK(!find(RDCUB_FILE, "System32\\drivers\\usbstor.sys", ""));
    CHECK(find(RDCUB_KEEP_FILE, "System32\\drivers\\USBSTOR.SYS", "") &&
          find(RDCUB_KEEP_FILE, "System32\\drivers\\USBHUB.SYS", "") &&
          find(RDCUB_KEEP_FILE, "System32\\drivers\\USBD.SYS", "") &&
          find(RDCUB_KEEP_FILE, "System32\\drivers\\HIDCLASS.SYS", "") &&
          find(RDCUB_KEEP_FILE, "System32\\drivers\\HIDPARSE.SYS", ""));
    CHECK(find(RDCUB_FILE, "System32\\drivers\\rdcuhlpr.sys", "") != 0);
    CHECK(checkNumber("SYSTEM\\ControlSet001\\Services\\USBSTOR", "Start", RDCUB_DWORD, 4, 0));
    CHECK(checkNumber("SYSTEM\\ControlSet002\\Services\\usbhub", "Start", RDCUB_DWORD, 4, 0));
    CHECK(find(RDCUB_VALUE, "SYSTEM\\ControlSet001\\Control\\CriticalDeviceDatabase\\PCI#VEN_1234&DEV_5678", "Service") != 0);
    o = find(RDCUB_VALUE, "SYSTEM\\ControlSet002\\Control\\CriticalDeviceDatabase\\USB#RDCUXHCI_HUB30", "ClassGUID");
    CHECK(o && wideText(&o->New, RDCUB_SZ, "{36FC9E60-C465-11CF-8056-444553540000}"));
    o = find(RDCUB_VALUE, "SYSTEM\\ControlSet001\\Services\\USBSTOR", "Start");
    CHECK(o && o->Old.Present && o->Old.Type == 0xfedcba98u && o->Old.Size == RDCUB_DATA &&
          o->Old.Bytes[RDCUB_DATA - 1] == 0xde);
    o = find(RDCUB_VALUE, "SYSTEM\\ControlSet001\\Services\\USBSTOR", "Group");
    CHECK(o && wideText(&o->Old, RDCUB_SZ, "SCSI miniport") &&
          wideText(&o->New, RDCUB_SZ, "SCSI miniport"));
    o = find(RDCUB_VALUE, "SYSTEM\\ControlSet002\\Services\\USBSTOR", "DependOnService");
    CHECK(o && wideText(&o->Old, RDCUB_MULTI, "usbhub") &&
          wideText(&o->New, RDCUB_MULTI, "usbhub"));
    wideState(&services[1].Group, RDCUB_SZ, "Boot Bus Extender");
    wideState(&services[1].Dependencies, RDCUB_MULTI, "usbhub20");
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    o = find(RDCUB_VALUE, "SYSTEM\\ControlSet001\\Services\\USBSTOR", "Group");
    CHECK(o && wideText(&o->New, RDCUB_SZ, "Boot Bus Extender"));
    o = find(RDCUB_VALUE, "SYSTEM\\ControlSet002\\Services\\USBSTOR", "DependOnService");
    CHECK(o && wideText(&o->New, RDCUB_MULTI, "usbhub20"));
    CHECK(RdcubCddbId("Usb\\class_08&subclass_06", norm) && !strcmp(norm, "USB#CLASS_08&SUBCLASS_06"));
    CHECK(!RdcubCddbId("PCI\\VEN_1111\\0", norm));
    CHECK(!RdcubCddbId("PCI#VEN_1111", norm));
    CHECK(!RdcubCddbId("PCI\\..", norm));
    fixture(RDCUB_OS_98SE, RDCUB_X86);
    obs.Controller = RDCUB_EHCI;
    obs.Explicit = obs.GroupComplete = 1;
    obs.Rows = rows;
    obs.RowCount = 3;
    for (i = 0; i < 2; ++i) {
        rows[i].Target.Kind = RDCUB_VALUE;
        strcpy(rows[i].Target.Path, i ? "Enum\\PCI\\VEN_1234&DEV_5679\\00" : "Enum\\PCI\\VEN_1234&DEV_5678\\00");
        strcpy(rows[i].Target.Name, "Driver");
    }
    rows[2].Target.Kind = RDCUB_GIVEBACK;
    strcpy(rows[2].Target.Path, "INF\\OTHER\\PRIOR.INF");
    readMode = 7;
    obs.OwnedIniLoad = 1;
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    CHECK(plan.Current == 0 && plan.Default == 0);
    CHECK(find(RDCUB_FILE, "SYSTEM\\RDCUMSBV.VXD", "") != 0);
    CHECK(checkNumber("System\\CurrentControlSet\\Services\\VxD\\RDCUMSBV", "Start", RDCUB_BINARY, 1, 0));
    CHECK(find(RDCUB_VALUE, "System\\CurrentControlSet\\Services\\VxD\\RDCUMSBV", "StaticVxD") != 0);
    CHECK(find(RDCUB_VALUE, rows[0].Target.Path, "Driver") && find(RDCUB_VALUE, rows[1].Target.Path, "Driver"));
    o = find(RDCUB_INI, "SYSTEM.INI", "");
    CHECK(o && o->Old.Size > o->New.Size && o->New.Type == 0x20u &&
          o->New.Size == sizeof("[386Enh]\r\nother=x\r\n") - 1 &&
          !memcmp(o->New.Bytes, "[386Enh]\r\nother=x\r\n", o->New.Size));
    o = find(RDCUB_GIVEBACK, "INF\\OTHER\\PRIOR.INF", "");
    CHECK(o && o->Backup && o->Old.Size == o->New.Size && o->Old.Bytes[0] == 0x12);
    strcpy(rows[2].Target.Path, "INF\\OTHER\\..\\PRIOR.INF");
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_REFUSED &&
          diag.Reason == RDCUB_OBSERVATION_BAD && !plan.Count);
    strcpy(rows[2].Target.Path, "INF\\OTHER\\NUL.INF");
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_REFUSED &&
          diag.Reason == RDCUB_OBSERVATION_BAD && !plan.Count);
}

#define REFUSE(reason) CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_REFUSED && \
    diag.Reason == (reason) && !plan.Count && !plan.Restart)

static void refusals(void)
{
    unsigned i;
    fixture(RDCUB_OS_XP, RDCUB_X86);
    obs.W9x = 1; REFUSE(RDCUB_FAMILY); obs.W9x = 0;
    obs.Running = 0; REFUSE(RDCUB_TARGET_UNSAFE); obs.Running = 1;
    obs.SafeTarget = 0; REFUSE(RDCUB_TARGET_UNSAFE); obs.SafeTarget = 1;
    obs.DiskKnown = 0; REFUSE(RDCUB_DISK); obs.DiskKnown = 1;
    obs.ControllerKnown = 0; REFUSE(RDCUB_CONTROLLER); obs.ControllerKnown = 1;
    obs.Eligible = 2; REFUSE(RDCUB_CONTROLLER); obs.Explicit = 1;
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    for (i = RDCUB_EHCI; i <= RDCUB_OHCI; ++i) {
        obs.Controller = i; REFUSE(RDCUB_ROUTE);
    }
    obs.Controller = RDCUB_XHCI;
    obs.OwnershipKnown = 0; REFUSE(RDCUB_OWNERSHIP); obs.OwnershipKnown = 1;
    obs.Foreign = 1; REFUSE(RDCUB_OWNERSHIP); obs.Foreign = 0;
    obs.UpgradeGuard = 1; REFUSE(RDCUB_OWNERSHIP); obs.UpgradeGuard = 0;
    obs.Admin = 0; REFUSE(RDCUB_PRIVILEGE); obs.Admin = 1;
    obs.SelectKnown = 0; REFUSE(RDCUB_SELECT); obs.SelectKnown = 1;
    obs.LastKnownGood = 1000; REFUSE(RDCUB_SELECT); obs.LastKnownGood = 3;
    obs.Default = 0; REFUSE(RDCUB_SELECT); obs.Default = 2;
    obs.Current = 1000; REFUSE(RDCUB_SELECT); obs.Current = 1;
    obs.JournalKnown = 0; REFUSE(RDCUB_TRANSACTION); obs.JournalKnown = 1;
    obs.BackupAvailable = 0; REFUSE(RDCUB_SPACE); obs.BackupAvailable = 1;
    obs.Default = 1; CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    CHECK(!find(RDCUB_VALUE, "SYSTEM\\ControlSet002\\Services\\USBSTOR", "Start"));
    obs.BackupFree = 0; REFUSE(RDCUB_SPACE); obs.BackupFree = 1000000;
    readMode = 1; REFUSE(RDCUB_OBSERVATION_BAD);
    readMode = 2; REFUSE(RDCUB_OWNERSHIP);
    readMode = 3; REFUSE(RDCUB_LIMIT);
    readMode = 5; REFUSE(RDCUB_LIMIT);
    readMode = 4;
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    CHECK(plan.Op[0].Backup == 1 && plan.Op[0].Old.Size == 123 && plan.Op[0].Old.Type == 1);
    readMode = 6; REFUSE(RDCUB_DEPENDENCY);
    readMode = 0;
    obs.SourceCount = 0; REFUSE(RDCUB_SOURCE_BAD); obs.SourceCount = 2;
    sources[1] = sources[0]; REFUSE(RDCUB_SOURCE_BAD); obs.SourceCount = 1;
    sources[0].Family = RDCUB_NTX64; REFUSE(RDCUB_SOURCE_BAD);
    source(RDCUB_NTX86); sources[0].Count--; REFUSE(RDCUB_SOURCE_BAD);
    source(RDCUB_NTX86); sources[0].Input[1] = sources[0].Input[0]; REFUSE(RDCUB_SOURCE_BAD);
    source(RDCUB_NTX86); strcpy(sources[0].Input[0].Path, "BOOT/../TXTSETUP.OEM"); REFUSE(RDCUB_SOURCE_BAD);
    source(RDCUB_NTX86); sources[0].Input[0].Size = RDCUB_MAX_IMAGE + 1; REFUSE(RDCUB_SOURCE_BAD);
    source(RDCUB_NTX86); sources[0].Input[0].Machine = RDCUB_AMD64; REFUSE(RDCUB_SOURCE_BAD);
    source(RDCUB_NTX86); sources[0].Input[0].Actual[0] = 0xf0; REFUSE(RDCUB_SOURCE_BAD);
    source(RDCUB_NTX86); sources[0].Version = 2; REFUSE(RDCUB_SOURCE_BAD);
    source(RDCUB_NTX86); sources[0].Proof &= ~RDCUB_CATALOG; REFUSE(RDCUB_SOURCE_BAD);
    source(RDCUB_NTX86); sources[0].Proof &= ~RDCUB_RETENTION; REFUSE(RDCUB_SOURCE_BAD);
    source(RDCUB_NTX86); sources[0].Proof &= ~RDCUB_DEPENDENCIES; REFUSE(RDCUB_SOURCE_BAD);
    source(RDCUB_NTX86); obs.ServiceCount = 2; REFUSE(RDCUB_DEPENDENCY); obs.ServiceCount = 4;
    strcpy(services[3].Service, "Disk"); REFUSE(RDCUB_DEPENDENCY); service(3, "rdcuhlpr");
    ids[2] = ids[1]; REFUSE(RDCUB_DUPLICATE);
    fixture(RDCUB_OS_NT31, RDCUB_X86);
    sources[0].Proof &= ~RDCUB_HOST_CONTRACT; REFUSE(RDCUB_SOURCE_BAD);
    source(RDCUB_NT31); obs.RowCount = 4; REFUSE(RDCUB_DEPENDENCY);
    obs.RowCount = 5; strcpy(rows[0].Target.Path, "Services\\rdcuxhci"); REFUSE(RDCUB_OBSERVATION_BAD);
    fixture(RDCUB_OS_ME, RDCUB_X86);
    obs.NusbCoherent = 0; REFUSE(RDCUB_OWNERSHIP); obs.NusbCoherent = 1;
    obs.StaticLoadKnown = 0; REFUSE(RDCUB_OBSERVATION_BAD); obs.StaticLoadKnown = 1;
    obs.ForeignStaticLoad = 1; REFUSE(RDCUB_OWNERSHIP); obs.ForeignStaticLoad = 0;
    obs.Controller = RDCUB_UHCI; REFUSE(RDCUB_ROUTE);
    obs.Explicit = obs.GroupComplete = 1;
    obs.OwnedIniLoad = 1; REFUSE(RDCUB_OBSERVATION_BAD); obs.OwnedIniLoad = 0;
    sources[0].Proof &= ~RDCUB_HANDOFF; REFUSE(RDCUB_SOURCE_BAD);
    source(RDCUB_W9X); sources[0].Proof &= ~RDCUB_BRIDGE; REFUSE(RDCUB_SOURCE_BAD);
    source(RDCUB_W9X); sources[0].Proof &= ~RDCUB_OWN_BUILD; REFUSE(RDCUB_SOURCE_BAD);
}

static void rerun(void)
{
    RDCUB_HASH a, b;
    RDCUB_INPUT first;
    fixture(RDCUB_OS_NT351, RDCUB_X86);
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    CHECK(RdcubPlanHash(&plan, scratch, sizeof(scratch), a));
    first = sources[0].Input[0];
    sources[0].Input[0] = sources[0].Input[1];
    sources[0].Input[1] = first;
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    CHECK(RdcubPlanHash(&plan, scratch, sizeof(scratch), b) && !memcmp(a, b, sizeof(a)));
    readMode = 4;
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    CHECK(RdcubPlanHash(&plan, scratch, sizeof(scratch), b) && memcmp(a, b, sizeof(a)));
    readMode = 0;
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    CHECK(RdcubJournalBegin(&plan, transaction, scratch, sizeof(scratch), &journal));
    CHECK(!memcmp(a, journal.PlanHash, sizeof(a)));
    CHECK(RdcubPlan(&obs, &journal, &plan, &diag) == RDCUB_REFUSED && diag.Reason == RDCUB_TRANSACTION);
    ++obs.Evidence[0];
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    CHECK(RdcubPlanHash(&plan, scratch, sizeof(scratch), b) && memcmp(a, b, sizeof(a)));
    --obs.Evidence[0];
    journal.Progress.Phase = RDCUB_COMMITTED;
    journal.Progress.Remaining = journal.Plan.Count;
    obs.Snapshot = &journal;
    obs.BackupFree = 0;
    CHECK(RdcubPlan(&obs, &journal, &plan, &diag) == RDCUB_OK && !plan.Count && !plan.Restart);
    readMode = 8;
    CHECK(RdcubPlan(&obs, &journal, &plan, &diag) == RDCUB_OK && !plan.Count && !plan.Restart);
    readMode = 0;
    ++sources[0].Input[0].Expected[0];
    ++sources[0].Input[0].Actual[0];
    CHECK(RdcubPlan(&obs, &journal, &plan, &diag) == RDCUB_REFUSED && diag.Reason == RDCUB_CHANGED);
    --sources[0].Input[0].Expected[0];
    --sources[0].Input[0].Actual[0];
    obs.Snapshot = 0;
    CHECK(RdcubPlan(&obs, &journal, &plan, &diag) == RDCUB_REFUSED && diag.Reason == RDCUB_CHANGED);
}

static void sharedControlSet(void)
{
    size_t size;
    fixture(RDCUB_OS_XP, RDCUB_X86);
    obs.Current = obs.Default = obs.LastKnownGood = 1;
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    CHECK(find(RDCUB_VALUE, "SYSTEM\\ControlSet001\\Services\\USBSTOR", "Start"));
    CHECK(!find(RDCUB_VALUE, "SYSTEM\\ControlSet002\\Services\\USBSTOR", "Start"));
    CHECK(RdcubJournalBegin(&plan, transaction, scratch, sizeof(scratch), &journal));
    size = RdcubJournalPack(&journal, packed, sizeof(packed));
    CHECK(size && RdcubJournalUnpack(packed, size, &decoded));
    CHECK(decoded.Plan.Current == 1 && decoded.Plan.Default == 1 && decoded.Plan.LastKnownGood == 1);
}

static void hostedInventory(void)
{
    const RDCUB_OP *o;
    RDCUB_ROW *image = &rows[5], *addReg = &rows[6];
    fixture(RDCUB_OS_NT4, RDCUB_X86);
    image->Target = rows[0].Target;
    strcpy(image->Target.Name, "ImagePath");
    wideState(&image->New, RDCUB_SZ, "\\SystemRoot\\System32\\drivers\\RDCUXHCI.SYS");
    obs.RowCount = 6;
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    o = find(RDCUB_VALUE, "SYSTEM\\ControlSet001\\Services\\WDMHOST\\Drivers\\rdcuxhci", "ImagePath");
    CHECK(o && wideText(&o->New, RDCUB_SZ, "\\SystemRoot\\System32\\drivers\\rdcuxhci.sys"));
    image->New.Bytes[2] = 'X';
    REFUSE(RDCUB_OBSERVATION_BAD);
    image->New.Bytes[2] = 'S';
    rows[6] = *image;
    obs.RowCount = 7;
    REFUSE(RDCUB_DUPLICATE);

    addReg->Target.Kind = RDCUB_VALUE;
    strcpy(addReg->Target.Path, "Services\\WDMHOST\\Drivers\\rdcuxhci\\AddReg\\PCI#VEN_1234&DEV_5678");
    strcpy(addReg->Target.Name, "Settings");
    wideState(&addReg->New, RDCUB_SZ, "kept");
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    o = find(RDCUB_VALUE, "SYSTEM\\ControlSet002\\Services\\WDMHOST\\Drivers\\rdcuxhci\\AddReg\\PCI#VEN_1234&DEV_5678", "Settings");
    CHECK(o && wideText(&o->New, RDCUB_SZ, "kept"));
}

static void afterRestore(void)
{
    static const RDCUB_HASH nextTransaction = {10};
    size_t size;
    fixture(RDCUB_OS_ME, RDCUB_X86);
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    CHECK(RdcubJournalBegin(&plan, transaction, scratch, sizeof(scratch), &journal));
    CHECK(RdcubJournalStep(plan.Count, &journal.Progress, RDCUB_BEGIN_UNDO, RDCUB_MAX_OPS,
                           RDCUB_FILE_DURABLE | RDCUB_MIRROR_DURABLE, &journal.Progress));
    CHECK(RdcubJournalStep(plan.Count, &journal.Progress, RDCUB_CLOSE, RDCUB_MAX_OPS,
                           RDCUB_FILE_DURABLE | RDCUB_MIRROR_DURABLE | RDCUB_ITEM_VERIFIED,
                           &journal.Progress));
    size = RdcubJournalPack(&journal, packed, sizeof(packed));
    CHECK(size && RdcubJournalUnpack(packed, size, &decoded));
    CHECK(RdcubPlan(&obs, &decoded, &plan, &diag) == RDCUB_OK && plan.Count && plan.Restart);
    CHECK(RdcubJournalBegin(&plan, nextTransaction, scratch, sizeof(scratch), &journal));
    CHECK(!memcmp(decoded.Transaction, transaction, sizeof(transaction)) &&
          decoded.Progress.Phase == RDCUB_CLOSED && journal.Progress.Phase == RDCUB_READY);
    obs.BackupAvailable = 0;
    CHECK(RdcubPlan(&obs, &decoded, &plan, &diag) == RDCUB_REFUSED && diag.Reason == RDCUB_SPACE);
    obs.BackupAvailable = 1;
    ++obs.Volume[0];
    CHECK(RdcubPlan(&obs, &decoded, &plan, &diag) == RDCUB_REFUSED && diag.Reason == RDCUB_TRANSACTION);
}

static void serviceRecipe(const char *path, const char *image, int legacy)
{
    static const char *const names[] = {"Start", "Type", "ErrorControl", "ImagePath", "Group", "DependOnService"};
    const RDCUB_OP *o;
    unsigned i;
    RDCUB_HASH hash;
    CHECK(checkNumber(path, "Start", RDCUB_DWORD, 4, 0));
    CHECK(checkNumber(path, "Type", RDCUB_DWORD, 4, 1));
    CHECK(checkNumber(path, "ErrorControl", RDCUB_DWORD, 4, 1));
    o = find(RDCUB_VALUE, path, "ImagePath");
    CHECK(o && wideText(&o->New, RDCUB_EXPAND, image));
    o = find(RDCUB_VALUE, path, "Group");
    if (legacy) CHECK(o && wideText(&o->New, RDCUB_SZ, "SCSI miniport"));
    for (i = 0; i < (legacy ? 5u : 6u); ++i) {
        unsigned index;
        o = find(RDCUB_VALUE, path, names[i]);
        CHECK(o != 0);
        if (!o) continue;
        index = (unsigned)(o - plan.Op);
        journal.Plan = plan;
        --journal.Plan.Count;
        memmove(journal.Plan.Op + index, journal.Plan.Op + index + 1,
                (journal.Plan.Count - index) * sizeof(*o));
        CHECK(!RdcubPlanHash(&journal.Plan, scratch, sizeof(scratch), hash));
    }
}

static void nativeRecipes(void)
{
    fixture(RDCUB_OS_NT4, RDCUB_X86);
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    serviceRecipe("SYSTEM\\ControlSet001\\Services\\WDMHOST", "\\SystemRoot\\System32\\drivers\\WDMHOST.sys", 1);
    serviceRecipe("SYSTEM\\ControlSet002\\Services\\rdcuboot", "\\SystemRoot\\System32\\drivers\\rdcuboot.sys", 1);
    fixture(RDCUB_OS_XP, RDCUB_X86);
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    serviceRecipe("SYSTEM\\ControlSet001\\Services\\rdcuxhci", "\\SystemRoot\\System32\\drivers\\rdcuxhci.sys", 0);
    serviceRecipe("SYSTEM\\ControlSet002\\Services\\rdcuhlpr", "\\SystemRoot\\System32\\drivers\\rdcuhlpr.sys", 0);
    serviceRecipe("SYSTEM\\ControlSet001\\Services\\USBSTOR", "\\SystemRoot\\System32\\drivers\\USBSTOR.sys", 0);
    serviceRecipe("SYSTEM\\ControlSet002\\Services\\usbhub", "\\SystemRoot\\System32\\drivers\\usbhub.sys", 0);
}

static void bootDiskWait(void)
{
    static const char current[] = "SYSTEM\\ControlSet001\\Services\\WDMHOST";
    static const char def[] = "SYSTEM\\ControlSet002\\Services\\WDMHOST";
    const RDCUB_OP *o;
    RDCUB_HASH hash;
    unsigned os, index;

    for (os = RDCUB_OS_NT31; os <= RDCUB_OS_NT4; ++os) {
        fixture(os, RDCUB_X86);
        CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
        CHECK(checkNumber(current, "BootDiskWaitMs", RDCUB_DWORD, 4, 25000));
        CHECK(checkNumber(def, "BootDiskWaitMs", RDCUB_DWORD, 4, 25000));
    }
    o = find(RDCUB_VALUE, def, "BootDiskWaitMs");
    if (!o) return;
    index = (unsigned)(o - plan.Op);
    journal.Plan = plan;
    journal.Plan.Op[index].New.Bytes[0] ^= 1;
    CHECK(!RdcubPlanHash(&journal.Plan, scratch, sizeof(scratch), hash));
    journal.Plan.Op[index] = *o;
    journal.Plan.Op[index].New.Type = RDCUB_BINARY;
    CHECK(!RdcubPlanHash(&journal.Plan, scratch, sizeof(scratch), hash));
    journal.Plan.Op[index] = *o;
    --journal.Plan.Count;
    memmove(journal.Plan.Op + index, journal.Plan.Op + index + 1,
            (journal.Plan.Count - index) * sizeof(*o));
    CHECK(!RdcubPlanHash(&journal.Plan, scratch, sizeof(scratch), hash));

    obs.Default = obs.Current;
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    CHECK(checkNumber(current, "BootDiskWaitMs", RDCUB_DWORD, 4, 25000));
    CHECK(!find(RDCUB_VALUE, def, "BootDiskWaitMs"));
}

static void guardedFileRestore(void)
{
    const RDCUB_OP *o;
    unsigned index;
    fixture(RDCUB_OS_XP, RDCUB_X86);
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    o = find(RDCUB_KEEP_FILE, "System32\\drivers\\USBSTOR.SYS", "");
    CHECK(o && !o->Backup && o->Old.Present && !memcmp(&o->Old, &o->New, sizeof(o->Old)));
    if (!o) return;
    index = (unsigned)(o - plan.Op);
    CHECK(RdcubJournalBegin(&plan, transaction, scratch, sizeof(scratch), &journal));
    journal.Progress.Phase = RDCUB_COMMITTED;
    journal.Progress.Remaining = plan.Count;
    CHECK(RdcubRestorePlan(&journal, 0, obs.Volume, obs.Os, obs.Width, 1, snapshot,
                           &journal, &restore, &diag) == RDCUB_OK &&
          restore.Action[index] == RDCUB_UNDO_ALREADY_OLD);
    readMode = 12;
    CHECK(RdcubRestorePlan(&journal, 0, obs.Volume, obs.Os, obs.Width, 1, snapshot,
                           &journal, &restore, &diag) == RDCUB_RECOVERY &&
          restore.Conflict == index + 1 && restore.Action[index] == RDCUB_UNDO_CONFLICT);
}

static void limits(void)
{
    unsigned i, base;
    size_t size;
    fixture(RDCUB_OS_NT4, RDCUB_X86);
    obs.SourceCount = RDCUB_MAX_INPUTS;
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    ++obs.SourceCount;
    REFUSE(RDCUB_LIMIT);
    obs.SourceCount = 1;
    base = sources[0].Count;
    sources[0].Count = RDCUB_MAX_INPUTS;
    REFUSE(RDCUB_SOURCE_BAD); /* In bounds, but no family has 16 valid roles. */
    ++sources[0].Count;
    REFUSE(RDCUB_LIMIT);
    sources[0].Count = base;
    obs.RowCount = RDCUB_MAX_ROWS + 1;
    REFUSE(RDCUB_LIMIT);
    for (i = 5; i < RDCUB_MAX_ROWS; ++i) {
        rows[i].Target.Kind = RDCUB_VALUE;
        strcpy(rows[i].Target.Path, "Services\\WDMHOST\\Drivers\\rdcuxhci\\AddReg\\PCI#VEN_1234&DEV_5678");
        sprintf(rows[i].Target.Name, "Setting%u", i);
        rows[i].New.Present = 1;
        rows[i].New.Type = RDCUB_BINARY;
        rows[i].New.Size = RDCUB_DATA;
        rows[i].New.Bytes[RDCUB_DATA - 1] = 0x89;
    }
    readMode = 10;
    obs.BackupFree = 0xffffffffu;
    obs.Default = obs.Current;
    obs.RowCount = RDCUB_MAX_ROWS;
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    obs.Default = 2;
    REFUSE(RDCUB_LIMIT);
    obs.RowCount = 6;
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK);
    base = plan.Count - 2; /* Each additional row adds one value per control set. */
    obs.RowCount = 5 + (RDCUB_MAX_OPS - base) / 2;
    CHECK(RdcubPlan(&obs, 0, &plan, &diag) == RDCUB_OK && plan.Count == RDCUB_MAX_OPS);
    CHECK(RdcubJournalBegin(&plan, transaction, scratch, sizeof(scratch), &journal));
    size = RdcubJournalPack(&journal, packed, sizeof(packed));
    CHECK(size > RDCUB_MAX_WIRE / 2 && RdcubJournalUnpack(packed, size, &decoded));
    CHECK(!RdcubJournalPack(&journal, packed, size - 1));
    CHECK(!RdcubJournalUnpack(packed, sizeof(packed), &decoded));
    ++obs.RowCount;
    REFUSE(RDCUB_LIMIT);
    obs.RowCount = 6;
    ++rows[5].New.Size;
    REFUSE(RDCUB_LIMIT);
}

static void iniRefusals(void)
{
    fixture(RDCUB_OS_98SE, RDCUB_X86);
    readMode = 7;
    REFUSE(RDCUB_OBSERVATION_BAD);
    readMode = 11;
    REFUSE(RDCUB_OBSERVATION_BAD);
    obs.OwnedIniLoad = 1;
    REFUSE(RDCUB_OBSERVATION_BAD);
    readMode = 9;
    REFUSE(RDCUB_LIMIT);
}

int main(void)
{
    families();
    recipes();
    refusals();
    rerun();
    sharedControlSet();
    hostedInventory();
    afterRestore();
    nativeRecipes();
    bootDiskWait();
    guardedFileRestore();
    limits();
    iniRefusals();
    printf("%u checks, %u failures\n", checks, failures);
    return failures != 0;
}
