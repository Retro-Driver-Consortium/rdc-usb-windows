/* test_ntinst.c - the install on Windows NT 3.1 to 4.0 under rdc-winwdm,
 * the rules alone (src/installer/rdcu_inst_nt.c; design record 0057,
 * section 6 and step 4; questions 1193 and 1318 to 1322): the older
 * systems' INF read as rdc-winwdm's HOSTCTL install /inf reads it, the
 * keys it gives each hosted driver, the boxes' filter (among the fixtures
 * one ticked and one unticked type sharing rdcuehci.sys, the unticked
 * type's controller ids absent from HardwareIds and from AddReg), the
 * reads before any change (Services\<NAME>), the end's
 * restart, usbd.sys, the install's record and the uninstall's rule; and
 * the repository's own older systems' INFs, staged as nt3-4. This
 * project's own suite.
 *
 * C89, built by tests/run-host-tests.ps1. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_nt.h"
#include "../installer/rdcu_inst_core.h"

#ifdef _WIN32
#define WW_DIR "..\\nt3-4\\"
#else
#define WW_DIR "../nt3-4/"
#endif

/* ---- helpers ------------------------------------------------------------- */

static int load(NTI_INF *inf, const char *text)
{
    return inst_nt_inf_load(inf, text, strlen(text));
}

static int find_id(const NTI_DRV *d, const char *id)
{
    int i;

    for (i = 0; i < d->IdCount; i++) {
        if (strcmp(d->Ids[i].Id, id) == 0) {
            return i;
        }
    }
    return -1;
}

/* The entry of a section by key and name, or NULL. */
static const NTI_VAL *find_val(const NTI_DRV *d, int sect, const char *key,
                               const char *name)
{
    int i;
    const NTI_SECT *s;

    if (sect < 0) {
        return NULL;
    }
    s = &d->Sects[sect];
    for (i = s->First; i < s->First + s->Count; i++) {
        if (strcmp(d->Vals[i].Key, key) == 0 &&
            strcmp(d->Vals[i].Name, name) == 0) {
            return &d->Vals[i];
        }
    }
    return NULL;
}

static unsigned long dword_of(const NTI_VAL *v)
{
    if (v == NULL || v->Type != NTI_REG_DWORD || v->Size != 4) {
        return 0xDEADBEEFUL;
    }
    return (unsigned long)v->Data[0] | ((unsigned long)v->Data[1] << 8) |
           ((unsigned long)v->Data[2] << 16) | ((unsigned long)v->Data[3] << 24);
}

/* The id at index i of a multi-string, or NULL. */
static const char *multi_at(const char *m, size_t size, int i)
{
    size_t p = 0;

    while (p < size && m[p] != '\0') {
        if (i == 0) {
            return m + p;
        }
        p += strlen(m + p) + 1;
        i--;
    }
    return NULL;
}

static int multi_has(const char *m, size_t size, const char *id)
{
    int i;
    const char *s;

    for (i = 0; (s = multi_at(m, size, i)) != NULL; i++) {
        if (strcmp(s, id) == 0) {
            return 1;
        }
    }
    return 0;
}

static char *read_file(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    char *b;
    long n;

    if (f == NULL) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    b = (char *)malloc((size_t)n + 1);
    if (b == NULL) {
        fclose(f);
        return NULL;
    }
    *len = fread(b, 1, (size_t)n, f);
    b[*len] = '\0';
    fclose(f);
    return b;
}

/* ---- the INF as HOSTCTL reads it ----------------------------------------- */

static void test_inf_lines(void)
{
    NTI_INF inf;
    char f[4][NTI_FIELD];
    char v[NTI_VALUE];
    int s;
    int c;

    CHECK(load(&inf,
               "; a comment line\r\n"
               "\r\n"
               "  [Version]  \r\n"
               "Signature=\"$CHICAGO$\" ; the signature\r\n"
               "Class = USB\r\n"
               "[Strings]\r\n"
               "Name = \"A; B\"\r\n"
               "Prov=\"Retro Driver Consortium\"\r\n"
               "[S]\r\n"
               "HKR,,Text,,\"x;y\" , %Prov% ,  last  \r\n"
               "key2 = %Name%\r\n"), "an INF loads");
    CHECK_EQ(inf.Count, 9, "comment-only and empty lines are dropped");
    CHECK(strcmp(inf.Line[0], "[Version]") == 0, "blanks around a line are taken away");
    CHECK(strcmp(inf.Line[1], "Signature=\"$CHICAGO$\"") == 0, "a comment is cut, and the blanks before it");
    CHECK(strcmp(inf.Line[4], "Name = \"A; B\"") == 0, "a ';' inside quotes is not a comment");
    CHECK_EQ(inst_nt_inf_section(&inf, "version"), 1, "a section is found without case");
    CHECK_EQ(inst_nt_inf_section(&inf, "Vers"), -1, "a section's name is matched whole");
    s = inst_nt_inf_section(&inf, "S");
    c = inst_nt_inf_fields(&inf, inf.Line[s], f, 4);
    CHECK_EQ(c, 4, "four fields kept of six (max 4)");
    CHECK(strcmp(f[0], "HKR") == 0 && f[1][0] == '\0' && strcmp(f[2], "Text") == 0, "the first fields");
    CHECK(strcmp(f[3], "") == 0, "an empty field");
    c = inst_nt_inf_fields(&inf, inf.Line[s], f, 4);
    CHECK(inst_nt_inf_value(&inf, s, "KEY2", v, sizeof(v)) && strcmp(v, "A; B") == 0,
          "a value by its key without case, %strings% expanded, quotes taken away");
    CHECK(!inst_nt_inf_value(&inf, s, "key3", v, sizeof(v)), "a key not there");
    CHECK(inst_nt_inf_value(&inf, inst_nt_inf_section(&inf, "Version"), "Class", v, sizeof(v)) &&
          strcmp(v, "USB") == 0, "Class read");
    inst_nt_inf_free(&inf);
    {
        char f6[6][NTI_FIELD];
        CHECK(load(&inf, "[Strings]\r\nProv=\"Retro Driver Consortium\"\r\n[S]\r\nHKR,,Text,,\"x;y\" , %Prov% , last\r\n"), "loads");
        s = inst_nt_inf_section(&inf, "S");
        c = inst_nt_inf_fields(&inf, inf.Line[s], f6, 6);
        CHECK_EQ(c, 6, "six fields");
        CHECK(strcmp(f6[4], "x;y") == 0, "a quoted field keeps its ';' and loses its quotes");
        CHECK(strcmp(f6[5], "Retro Driver Consortium") == 0, "a %string% field expanded and trimmed");
        inst_nt_inf_free(&inf);
    }
}

/* A fixture in the older systems' form: two controller types of one
 * driver, a child, an id spelled only in a comment, each kind of HKR line
 * HOSTCTL takes, a .HW and an .Interfaces section, and the Function each
 * .Services section gives. */
static const char fixture[] =
    "; PCI\\VEN_1234&DEV_5678 named in a comment: HOSTCTL's raw scan takes it\r\n"
    "[Version]\r\n"
    "Signature=\"$CHICAGO$\"\r\n"
    "Class=USB\r\n"
    "ClassGUID={36FC9E60-C465-11CF-8056-444553540000}\r\n"
    "[Manufacturer]\r\n"
    "%Mfg%=Models\r\n"
    "[Models]\r\n"
    "%U%=Ctl.Dev,pci\\cc_0c0300\r\n"
    "%E%=Ctl.Dev,PCI\\CC_0C0320\r\n"
    "%R%=Root.Dev,USB\\RDCUEHCI_ROOT_HUB\r\n"
    "%O%=Other.Dev,USB\\RDCUEHCI_OTHER\r\n"
    "%E%=Root.Dev,PCI\\CC_0C0320\r\n"
    "[Models.NTamd64]\r\n"
    "%E%=Ctl.Dev,PCI\\CC_0C0330\r\n"
    "[Ctl.Dev]\r\n"
    "AddReg=Ctl.Win95\r\n"
    "[Ctl.Dev.NT]\r\n"
    "AddReg=Ctl.AddReg, Ctl.More\r\n"
    "[Ctl.Dev.NT.HW]\r\n"
    "AddReg=Ctl.Hw\r\n"
    "[Ctl.Dev.NT.Interfaces]\r\n"
    "AddInterface={11111111-2222-3333-4444-555555555555},Ref1,Ctl.If\r\n"
    "[Ctl.If]\r\n"
    "AddReg=Ctl.IfReg\r\n"
    "[Ctl.IfReg]\r\n"
    "HKR,,IfValue,0x00010001,7\r\n"
    "[Ctl.Dev.NT.Services]\r\n"
    "AddService=rdcutest,0x00000002,Svc\r\n"
    "[Ctl.Win95]\r\n"
    "HKR,,Win95Only,0x00010003,1\r\n"
    "[Ctl.AddReg]\r\n"
    "HKR,,Dword,0x00010003,1024\r\n"
    "HKR,,Bytes,0x00010001,01,02\r\n"
    "HKR,,Bin,1,01\r\n"
    "HKR,,Text,0x00000002,\"auto\"\r\n"
    "HKR,,Expand,0x00020000,\"%%SystemRoot%%\"\r\n"
    "HKR,,Multi,0x00010000,a,b\r\n"
    "HKR,Sub,Deep,0x00010001,0x10\r\n"
    "HKLM,Software\\X,Never,0x00010001,1\r\n"
    "[Ctl.More]\r\n"
    "HKR,,Gone,4\r\n"
    "[Ctl.Hw]\r\n"
    "HKR,,HwValue,0x00010001,3\r\n"
    "[Root.Dev.NT]\r\n"
    "[Root.Dev.NT.Services]\r\n"
    "AddService=rdcutest,0x00000000,Svc\r\n"
    "[Other.Dev.NT.Services]\r\n"
    "AddService=another,0x00000002,Svc\r\n"
    "[Svc]\r\n"
    "ServiceType=1\r\n"
    "[Strings]\r\n"
    "Mfg=\"Retro Driver Consortium\"\r\n"
    "U=\"U\"\r\nE=\"E\"\r\nR=\"R\"\r\nO=\"O\"\r\n";

static void test_fixture(void)
{
    NTI_INF inf;
    NTI_DRV *d = (NTI_DRV *)malloc(sizeof(NTI_DRV));
    char ids[2048];
    size_t n;
    int has[NTI_TYPES];
    int ticked[NTI_TYPES];
    int u;
    int e;
    int r;
    int o;
    int raw;
    int c3;
    const NTI_VAL *v;

    if (d == NULL) {
        CHECK(0, "memory");
        return;
    }
    CHECK(load(&inf, fixture), "the fixture loads");
    CHECK(inst_nt_drv_read(&inf, "rdcutest", "rdcutest.sys", NTI_T_EHCI, d), "the fixture is read");
    CHECK_EQ(d->Error, NTI_E_NONE, "no error");
    /* The ids: the raw scan's first (the comment's id), then the
     * undecorated models', upper case, each once; the decorated models
     * section is not read. */
    CHECK_EQ(d->IdCount, 5, "five ids");
    raw = find_id(d, "PCI\\VEN_1234&DEV_5678");
    u = find_id(d, "PCI\\CC_0C0300");
    e = find_id(d, "PCI\\CC_0C0320");
    r = find_id(d, "USB\\RDCUEHCI_ROOT_HUB");
    o = find_id(d, "USB\\RDCUEHCI_OTHER");
    c3 = find_id(d, "PCI\\CC_0C0330");
    CHECK(raw == 0 && u == 1 && e == 2 && r == 3 && o == 4, "the ids in HOSTCTL's order, upper-cased");
    CHECK_EQ(c3, -1, "an id of a decorated models section is not taken");
    CHECK_EQ(d->Ids[raw].Sect, -1, "an id of the raw scan alone has no install section");
    CHECK_EQ(d->Ids[raw].Type, NTI_T_EHCI, "a PCI id with no class code takes the INF's type");
    CHECK_EQ(d->Ids[u].Type, NTI_T_UHCI, "PCI\\CC_0C0300 is UHCI");
    CHECK_EQ(d->Ids[e].Type, NTI_T_EHCI, "PCI\\CC_0C0320 is EHCI");
    CHECK_EQ(d->Ids[r].Type, NTI_T_CHILD, "a USB id is a child");
    CHECK(d->Ids[u].Sect >= 0 && d->Ids[u].Sect == d->Ids[e].Sect, "the two controllers share Ctl.Dev");
    CHECK(strcmp(d->Sects[d->Ids[e].Sect].Name, "Ctl.Dev") == 0,
          "a second models line of an id already read changes nothing");
    CHECK_EQ(d->SectCount, 3, "three install sections");
    CHECK(strcmp(d->Class, "USB") == 0, "the class");
    CHECK(strcmp(d->ClassGuid, "{36FC9E60-C465-11CF-8056-444553540000}") == 0, "the class GUID");
    /* Ctl.Dev: the .NT section's AddReg into Driver, .HW into Hardware,
     * the interface, Function 1. */
    {
        int s = d->Ids[u].Sect;
        CHECK_EQ(d->Sects[s].Function, 1, "AddService with 0x2 names the function driver: 1");
        CHECK(find_val(d, s, "Driver", "") != NULL && find_val(d, s, "Driver", "")->KeyOnly, "the Driver key made");
        CHECK(find_val(d, s, "Driver", "Win95Only") == NULL, "the undecorated section is not read beside .NT");
        CHECK_EQ(dword_of(find_val(d, s, "Driver", "Dword")), 1024, "a DWORD of one field, base 0");
        CHECK_EQ(dword_of(find_val(d, s, "Driver", "Bytes")), 0x0201, "a DWORD of two fields, hex bytes, low first");
        v = find_val(d, s, "Driver", "Bin");
        CHECK(v != NULL && v->Type == NTI_REG_BINARY && v->Size == 1 && v->Data[0] == 1, "flag 1: REG_BINARY of hex bytes");
        v = find_val(d, s, "Driver", "Text");
        CHECK(v != NULL && v->Type == NTI_REG_SZ && v->Size == 5 && memcmp(v->Data, "auto", 5) == 0,
              "flag 2 (no type bits): REG_SZ, quotes taken away");
        v = find_val(d, s, "Driver", "Expand");
        CHECK(v != NULL && v->Type == NTI_REG_EXPAND_SZ, "flag 0x20000: REG_EXPAND_SZ");
        v = find_val(d, s, "Driver", "Multi");
        CHECK(v != NULL && v->Type == NTI_REG_MULTI_SZ && v->Size == 5 && memcmp(v->Data, "a\0b\0", 5) == 0,
              "flag 0x10000: REG_MULTI_SZ with its closing NUL");
        CHECK_EQ(dword_of(find_val(d, s, "Driver\\Sub", "Deep")), 0x10, "a subkey's value below Driver");
        CHECK(find_val(d, s, "Driver", "Never") == NULL, "an HKLM line is not taken");
        v = find_val(d, s, "Driver", "Gone");
        CHECK(v != NULL && v->Delete, "flag 4: the value deleted");
        CHECK(find_val(d, s, "Hardware", "") != NULL, "the Hardware key made");
        CHECK_EQ(dword_of(find_val(d, s, "Hardware", "HwValue")), 3, "the .HW section's value");
        CHECK(find_val(d, s, "Interfaces\\Ref1", "") != NULL, "the interface's key by its reference");
        CHECK_EQ(dword_of(find_val(d, s, "Interfaces\\Ref1", "IfValue")), 7, "the interface's value");
    }
    CHECK_EQ(d->Sects[d->Ids[r].Sect].Function, 0, "AddService without 0x2: 0");
    CHECK_EQ(d->Sects[d->Ids[r].Sect].Count, 0, "an empty .NT section: no Driver key");
    CHECK_EQ(d->Sects[d->Ids[o].Sect].Function, -1, "AddService of another name only: -1");
    /* The types, the boxes. */
    CHECK_EQ(inst_nt_drv_types(d, has), 2, "two box types");
    CHECK(has[NTI_T_UHCI] && has[NTI_T_EHCI] && !has[NTI_T_OHCI] && !has[NTI_T_XHCI], "UHCI and EHCI");
    n = inst_nt_hwids(d, ids, sizeof(ids));
    CHECK_EQ(n, strlen("PCI\\VEN_1234&DEV_5678") + 1 + strlen("PCI\\CC_0C0300") + 1 +
                strlen("PCI\\CC_0C0320") + 1 + strlen("USB\\RDCUEHCI_ROOT_HUB") + 1 +
                strlen("USB\\RDCUEHCI_OTHER") + 1 + 1, "every id with its NUL, and the closing NUL");
    CHECK(strcmp(multi_at(ids, n, 0), "PCI\\VEN_1234&DEV_5678") == 0, "HardwareIds in HOSTCTL's order");
    /* One ticked (EHCI) and one unticked (UHCI) type sharing the driver
     * (design record 0057, section 6): the unticked type's controller ids
     * leave HardwareIds, and no AddReg key is written for them (the
     * writer takes only kept ids). */
    memset(ticked, 0, sizeof(ticked));
    ticked[NTI_T_EHCI] = 1;
    CHECK_EQ(inst_nt_drv_filter(d, ticked), 2, "EHCI's id and the raw scan's EHCI-typed id kept");
    CHECK(!d->Ids[u].Kept, "the UHCI id is left out");
    CHECK(d->Ids[e].Kept && d->Ids[r].Kept && d->Ids[o].Kept, "EHCI's id and the children kept");
    n = inst_nt_hwids(d, ids, sizeof(ids));
    CHECK(!multi_has(ids, n, "PCI\\CC_0C0300"), "UHCI's id absent from HardwareIds");
    CHECK(multi_has(ids, n, "PCI\\CC_0C0320") && multi_has(ids, n, "USB\\RDCUEHCI_ROOT_HUB"),
          "EHCI's id and the child in HardwareIds");
    memset(ticked, 0, sizeof(ticked));
    CHECK_EQ(inst_nt_drv_filter(d, ticked), 0, "no box ticked: nothing to serve");
    CHECK_EQ(inst_nt_hwids(d, ids, 8), 0, "a buffer too small: 0");
    inst_nt_inf_free(&inf);
    free(d);
}

static void test_ids_keys(void)
{
    char k[NTI_PATH];

    CHECK_EQ(inst_nt_id_type("PCI\\CC_0C0310", NTI_T_HOST), NTI_T_OHCI, "OHCI by class code");
    CHECK_EQ(inst_nt_id_type("PCI\\CC_0C0330&X", NTI_T_HOST), NTI_T_XHCI, "xHCI by class code, with more after");
    CHECK_EQ(inst_nt_id_type("PCI\\CC_0C0340", NTI_T_HOST), NTI_T_HOST, "USB4's class code: the INF's type");
    CHECK_EQ(inst_nt_id_type("PCI\\VEN_8086&DEV_15BF", NTI_T_HOST), NTI_T_HOST, "a maker's id: the INF's type");
    CHECK_EQ(inst_nt_id_type("USB\\RDCUXHCI_HUB", NTI_T_XHCI), NTI_T_CHILD, "a child");
    CHECK(inst_nt_drv_key("rdcuxhci", k, sizeof(k)) &&
          strcmp(k, "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Drivers\\rdcuxhci") == 0, "the driver's key");
    CHECK(inst_nt_addreg_key("rdcuxhci", "PCI\\VEN_1B36&DEV_000D", k, sizeof(k)) &&
          strcmp(k, "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Drivers\\rdcuxhci\\AddReg\\PCI#VEN_1B36&DEV_000D") == 0,
          "an id's key, its backslashes written #");
    CHECK(!inst_nt_addreg_key("rdcuxhci", "PCI\\VEN_1B36&DEV_000D", k, 40), "too long: refused");
    CHECK(inst_nt_image_path("rdcuehci.sys", k, sizeof(k)) &&
          strcmp(k, "\\SystemRoot\\System32\\drivers\\rdcuehci.sys") == 0, "ImagePath as HOSTCTL install writes it");
}

/* ---- the repository's older systems' INFs ------------------------------- */

static NTI_DRV *read_real(const char *file, const char *name, const char *image, int pciType)
{
    char path[256];
    char *text;
    size_t len = 0;
    NTI_INF inf;
    NTI_DRV *d = (NTI_DRV *)malloc(sizeof(NTI_DRV));

    strcpy(path, WW_DIR);
    strcat(path, file);
    text = read_file(path, &len);
    CHECK(text != NULL, file);
    if (text == NULL || d == NULL) {
        free(text);
        free(d);
        return NULL;
    }
    CHECK(inst_nt_inf_load(&inf, text, len), "loads");
    CHECK(inst_nt_drv_read(&inf, name, image, pciType, d), file);
    if (strcmp(file, "rdcuehcw.inf") == 0) {
        int i = inst_nt_inf_section(&inf, "Ehci.Settings95.AddReg");
        int found = 0;

        for (; i >= 0 && i < inf.Count && inf.Line[i][0] != '['; i++) {
            if (strcmp(inf.Line[i], "HKR,,RdcUsbInterruptMode,3,00,00,00,00") == 0) {
                found++;
            }
        }
        CHECK_EQ(found, 1, "Windows 95 writes RdcUsbInterruptMode as binary 0");
    }
    inst_nt_inf_free(&inf);
    free(text);
    return d;
}

static void test_real(void)
{
    NTI_DRV *d;
    int has[NTI_TYPES];
    int ticked[NTI_TYPES];
    char *ids = (char *)malloc(NTI_IDS * NTI_ID);
    size_t n;
    int i;

    if (ids == NULL) {
        CHECK(0, "memory");
        return;
    }
    d = read_real("rdcuehcw.inf", "rdcuehci", "rdcuehci.sys", NTI_T_EHCI);
    if (d != NULL) {
        int s;
        CHECK_EQ(d->IdCount, 13, "rdcuehcw.inf: three controllers' class codes, five EHCI controllers' vendor and device ids (question 1380), three root hubs, the hub and the composite device");
        /* Question 1380: the vendor and device ids Windows 95 needs are
         * EHCI controllers', which the INF's own type types right here. */
        CHECK_EQ(d->Ids[find_id(d, "PCI\\VEN_8086&DEV_293A")].Type, NTI_T_EHCI, "a vendor and device id of rdcuehcw.inf typed EHCI");
        CHECK_EQ(d->Ids[find_id(d, "PCI\\VEN_1033&DEV_00E0")].Type, NTI_T_EHCI, "NEC's EHCI id typed EHCI");
        CHECK_EQ(inst_nt_drv_types(d, has), 3, "rdcuehcw.inf serves UHCI, OHCI and EHCI");
        CHECK(!has[NTI_T_XHCI], "not xHCI");
        s = d->Ids[find_id(d, "PCI\\CC_0C0320")].Sect;
        CHECK_EQ(d->Sects[s].Function, 1, "rdcuehci is the controllers' function driver");
        CHECK_EQ(dword_of(find_val(d, s, "Driver", "RdcUsbOhciOutPackets")), 0, "RdcUsbOhciOutPackets at its default");
        CHECK_EQ(dword_of(find_val(d, s, "Driver", "RdcUsbLogVerbosity")), 1, "RdcUsbLogVerbosity 1");
        CHECK_EQ(dword_of(find_val(d, s, "Driver", "RdcUsbForceBulkOnly")), 0,
                 "RdcUsbForceBulkOnly 0: UAS served on NT 3.1 to 4.0 by rdcumsc.sys (function-drivers record 0057)");
        CHECK_EQ(dword_of(find_val(d, s, "Driver", "RdcUsbBulkOnlyOwnId")), 1, "RdcUsbBulkOnlyOwnId 1");
        CHECK_EQ(dword_of(find_val(d, s, "Driver", "RdcUsbInterruptMode")), 0, "NT writes RdcUsbInterruptMode as DWORD 0");
        CHECK_EQ(dword_of(find_val(d, s, "Driver", "RdcUsbIsoBeforeInterrupt")), 1, "RdcUsbIsoBeforeInterrupt 1");
        CHECK_EQ(d->Sects[s].Count, 11, "the Driver key and its ten settings");
        s = d->Ids[find_id(d, "USB\\RDCUUHCI_ROOT_HUB")].Sect;
        CHECK_EQ(d->Sects[s].Count, 0, "a root hub's .NT section writes no value");
        CHECK_EQ(d->Sects[s].Function, 1, "rdcuehci is the root hub's function driver");
        CHECK(strcmp(d->Class, "USB") == 0, "class USB");
        /* EHCI and OHCI ticked, UHCI not: one driver, a type left out. */
        memset(ticked, 0, sizeof(ticked));
        ticked[NTI_T_EHCI] = 1;
        ticked[NTI_T_OHCI] = 1;
        CHECK_EQ(inst_nt_drv_filter(d, ticked), 7, "seven controller ids kept: OHCI's and EHCI's class codes and the five EHCI vendor and device ids");
        n = inst_nt_hwids(d, ids, NTI_IDS * NTI_ID);
        CHECK(!multi_has(ids, n, "PCI\\CC_0C0300"), "UHCI's class code left out");
        CHECK(multi_has(ids, n, "PCI\\VEN_8086&DEV_24CD"), "an EHCI vendor and device id kept with the EHCI box");
        CHECK(multi_has(ids, n, "USB\\RDCUUHCI_ROOT_HUB"), "the driver's own child ids kept, UHCI's root hub among them");
        free(d);
    }
    d = read_real("rdcuxhcw.inf", "rdcuxhci", "rdcuxhci.sys", NTI_T_XHCI);
    if (d != NULL) {
        int s;
        int first = find_id(d, "PCI\\VEN_1002&DEV_7316");
        int cc = find_id(d, "PCI\\CC_0C0330");
        CHECK(first == 0, "rdcuxhcw.inf: the raw scan's first id leads");
        CHECK(cc > first, "the class code after the makers' ids (it comes from the models, not the raw scan)");
        CHECK_EQ(inst_nt_drv_types(d, has), 1, "rdcuxhcw.inf serves xHCI alone");
        CHECK(has[NTI_T_XHCI], "xHCI");
        s = d->Ids[cc].Sect;
        CHECK(s >= 0 && strcmp(d->Sects[s].Name, "Xhci.Dev") == 0, "the class code's section");
        CHECK_EQ(d->Sects[s].Function, 1, "rdcuxhci is the function driver");
        {
            const NTI_VAL *v = find_val(d, s, "Driver", "Controller");
            CHECK(v != NULL && v->Type == NTI_REG_BINARY && v->Size == 1 && v->Data[0] == 1,
                  "Controller, REG_BINARY 01, as Windows 2000 gets it");
        }
        {
            const NTI_VAL *v = find_val(d, s, "Driver", "RdcUsbFastPollFsLs");
            CHECK(v != NULL && v->Type == NTI_REG_DWORD && v->Size == 4 &&
                      dword_of(v) == 0,
                  "fast polling defaults off as a four-byte NT DWORD");
        }
        CHECK_EQ(dword_of(find_val(d, s, "Driver", "RdcUsbResumeKeepBot")), 1,
                 "RdcUsbResumeKeepBot at Windows 2000's default (Xhci.BotKeep.AddReg)");
        CHECK_EQ(dword_of(find_val(d, s, "Driver", "RdcUsbForceBulkOnly")), 0,
                 "rdcuxhcw.inf: RdcUsbForceBulkOnly 0, UAS served by rdcumsc.sys (design record 0079, section 8)");
        CHECK_EQ(dword_of(find_val(d, s, "Driver", "RdcUsbBulkOnlyOwnId")), 1, "rdcuxhcw.inf: RdcUsbBulkOnlyOwnId 1");
        CHECK_EQ(dword_of(find_val(d, s, "Driver", "RdcUsbIntelPortSwitchReady")), 0,
                 "the .NT section's value Windows 95's section lacks");
        for (i = 0; i < d->IdCount; i++) {
            if (d->Ids[i].Type == NTI_T_XHCI && d->Ids[i].Sect != s) {
                CHECK(0, "every xHCI id in Xhci.Dev");
                break;
            }
        }
        memset(ticked, 0, sizeof(ticked));
        CHECK_EQ(inst_nt_drv_filter(d, ticked), 0, "the xHCI box unticked: nothing to serve");
        free(d);
    }
    d = read_real("rdcucmw.inf", "rdcucm", "rdcucm.sys", NTI_T_HOST);
    if (d != NULL) {
        int s = d->Ids[0].Sect;
        CHECK_EQ(inst_nt_drv_types(d, has), 0, "rdcucmw.inf serves no box type");
        for (i = 0; i < d->IdCount; i++) {
            CHECK(d->Ids[i].Type == NTI_T_HOST, "every id of rdcucmw.inf is a host no box names");
        }
        CHECK(s >= 0 && d->Sects[s].Function == 1, "rdcucm is the hosts' function driver");
        {
            const NTI_VAL *v = find_val(d, s, "Driver", "RdcUsbCmTunnelBridge");
            CHECK(v != NULL && v->Type == NTI_REG_SZ && strcmp((const char *)v->Data, "auto") == 0,
                  "RdcUsbCmTunnelBridge, REG_SZ auto");
        }
        CHECK_EQ(dword_of(find_val(d, s, "Driver", "RdcUsbCmBridgeReq")), 1, "the NT 5 path's value (Cm.ValuesNt5)");
        CHECK(find_val(d, s, "Driver", "RdcUsbCmNoIrqStart") == NULL, "Windows 95's value is not on NT");
        memset(ticked, 0, sizeof(ticked));
        CHECK(inst_nt_drv_filter(d, ticked) > 0, "no box filters the connection manager");
        free(d);
    }
    free(ids);
}

/* The class drivers' INFs of design record 0071: each driver's ids are the
 * devices' own (children), no box filters them, and inst_nt_drv_in keeps
 * them whatever the boxes. */
static void test_audio(void)
{
    static const char *const files[] = {
        "rdcuauwn.inf", "rdcuaud.sys", "rdcumdwn.inf", "rdcumidi.sys"
    };
    static const char *const audioIds[] = {
        "USB\\CLASS_01&SUBCLASS_01&PROT_00",
        "USB\\CLASS_01&SUBCLASS_00&PROT_20",
        "USB\\CLASS_01&SUBCLASS_01&PROT_20"
    };
    static const struct {
        const char *Name;
        unsigned long Value;
    } defaults[] = {
        { "RdcUsbAudioQueueMs", 32 }, { "RdcUsbAudioFeedbackLoss", 0 },
        { "RdcUsbAudioQueueGrow", 0 }, { "RdcUsbAudioAltHoldMs", 200 },
        { "RdcUsbAudioAltReleaseMs", 2000 }, { "RdcUsbAudioUac3", 0 },
        { "RdcUsbMidiUmp", 0 }
    };
    char *on[] = { "setup", "/audio", "/list" };
    char *off[] = { "setup", "/noaudio", "/yes" };
    char *both[] = { "setup", "/audio", "/noaudio" };
    char *uninstall[] = { "setup", "/noaudio", "/uninstall" };
    char *devices[] = { "setup", "/audio", "/devices" };
    char err[256], key[NTI_PATH];
    INST_OPTS opts;
    int i, j, state, code, nums;
    int states[NTI_AUDIO_FILES];
    NTI_DRV *d;

    CHECK(inst_nt_audio_os(1, 3, 1), "NT 3.1");
    CHECK(inst_nt_audio_os(1, 3, 10), "NT 3.1 alternate version reading");
    CHECK(inst_nt_audio_os(1, 3, 50), "NT 3.50");
    CHECK(inst_nt_audio_os(1, 3, 51), "NT 3.51");
    CHECK(inst_nt_audio_os(1, 4, 0), "NT 4.0");
    CHECK(!inst_nt_audio_os(0, 4, 0), "Windows 95 cannot select audio");
    CHECK(!inst_nt_audio_os(1, 5, 0), "Windows 2000 cannot select hosted audio");
    CHECK(!inst_nt_audio_os(1, 3, 0), "unsupported NT version");
    CHECK(inst_parse_args(3, on, &opts, err, sizeof(err)) == 0 &&
          opts.Audio && !opts.NoAudio && opts.List, "audio plan switch");
    CHECK(inst_parse_args(3, off, &opts, err, sizeof(err)) == 0 &&
          opts.NoAudio && !opts.Audio && opts.Yes, "skip audio switch");
    CHECK(inst_parse_args(3, both, &opts, err, sizeof(err)) != 0,
          "conflicting choices refused");
    CHECK(inst_parse_args(3, uninstall, &opts, err, sizeof(err)) != 0,
          "audio switch refused on uninstall");
    CHECK(inst_parse_args(3, devices, &opts, err, sizeof(err)) != 0,
          "audio switch refused for device listing");
    for (i = 0; i < 81; i++) {
        code = i;
        for (j = 0; j < NTI_AUDIO_FILES; j++) {
            states[j] = code % 3 - 1;
            code /= 3;
        }
        state = i == 40 ? NTI_ABSENT : i == 80 ? NTI_PRESENT : NTI_UNREAD;
        CHECK_EQ(inst_nt_audio_set(states), state, "complete audio package");
        CHECK_EQ(inst_nt_audio_choice(state, 0),
                 state == NTI_UNREAD ? NTI_UNREAD : NTI_ABSENT,
                 "audio defaults to skipped, incomplete set fails");
        CHECK_EQ(inst_nt_audio_choice(state, 1),
                 state == NTI_PRESENT ? NTI_PRESENT : NTI_UNREAD,
                 "audio selection requires the complete set");
    }
    for (state = NTI_UNREAD; state <= NTI_PRESENT; state++) {
        for (i = NTI_UNREAD; i <= NTI_PRESENT; i++) {
            CHECK_EQ(inst_nt_audio_keys_gone(state, i),
                     state == NTI_ABSENT && i == NTI_ABSENT,
                     "keep staged files when either hosted key may remain");
        }
        for (i = 0; i <= 1; i++) {
            for (j = 0; j <= 1; j++) {
                CHECK_EQ(inst_nt_audio_owned(state, i, j),
                    state == NTI_ABSENT || (state == NTI_PRESENT && i && j),
                    "replace only recorded matching audio payload");
            }
        }
    }
    for (i = 0; i < NTI_AUDIO_FILES; i++) {
        const char *native = inst_pkg_rel(INST_FAM_9X, files[i]);
        /* The images are in both folders, an INF in the folder of its own
         * system: the NT ones, rdcuauwn.inf and rdcumdwn.inf, in nt3-4. */
        CHECK(inst_pkg_rel(INST_FAM_NT34, files[i]) != NULL &&
              (inst_pkg_rel(INST_FAM_95, files[i]) != NULL) ==
              (strstr(files[i], ".sys") != NULL),
              "audio file carried for nt3-4, its image for 95 too");
        if (inst_eq(files[i], "rdcumidi.sys")) {
            CHECK(native != NULL &&
                  inst_eq(native, "USBDRV\\midi\\98-me\\rdcumidi.sys"),
                  "native MIDI uses its separate 98/ME set");
        } else if (inst_eq(files[i], "rdcuaud.sys")) {
            CHECK(native != NULL &&
                  inst_eq(native, "USBDRV\\audio\\98-me\\rdcuaud.sys"),
                  "the native audio image comes from the separate 98/ME set");
        } else {
            CHECK(native == NULL, "hosted audio file excluded from 98/ME native route");
        }
        CHECK(!inst_nt_own_name(files[i]), "no audio removal by file name");
    }
    CHECK(!inst_nt_own_name("WDMWAVE.DLL"), "external WinMM image unowned");
    for (i = 0; i < 2; i++) {
        const char *service = i == 0 ? "rdcuaud" : "rdcumidi";
        d = read_real(files[i * 2], service, files[i * 2 + 1], NTI_T_CHILD);
        if (d == NULL) {
            continue;
        }
        nums = i == 0 ? 3 : 1;
        CHECK_EQ(d->IdCount, nums, "only hosted class IDs");
        CHECK(strcmp(d->Class, "MEDIA") == 0, "MEDIA class");
        CHECK(inst_nt_drv_key(service, key, sizeof(key)) &&
              strstr(key, "\\WDMHOST\\Drivers\\") != NULL &&
              strcmp(strrchr(key, '\\') + 1, service) == 0,
              "distinct hosted service");
        for (j = 0; j < nums; j++) {
            const char *id = i == 0 ? audioIds[j] :
                             "USB\\CLASS_01&SUBCLASS_03&PROT_00";
            int k = find_id(d, id);
            CHECK(k >= 0, id);
            if (k >= 0) {
                int n, sect = d->Ids[k].Sect;
                CHECK(sect >= 0 && d->Ids[k].Type == NTI_T_CHILD,
                      "hosted function section");
                if (sect < 0) continue;
                CHECK_EQ(d->Sects[sect].Function, 1, "function service");
                CHECK_EQ(d->Sects[sect].Count, i == 0 ? 8 : 2,
                         "no native multimedia settings imported");
                for (n = i == 0 ? 0 : 6; n < 7; n++) {
                    const NTI_VAL *v = find_val(d, sect, "Driver", defaults[n].Name);
                    CHECK(v != NULL && v->Type == NTI_REG_DWORD, defaults[n].Name);
                    CHECK_EQ(dword_of(v), defaults[n].Value, "class setting default");
                }
            }
        }
        free(d);
    }
}

static void test_class(void)
{
    NTI_DRV *d;
    int has[NTI_TYPES];
    int ticked[NTI_TYPES];
    int i;

    d = read_real("rdcuhdu.inf", "rdcuhdu", "rdcuhdu.sys", NTI_T_CHILD);
    if (d != NULL) {
        CHECK_EQ(d->IdCount, 2, "rdcuhdu.inf: the two HID class ids");
        CHECK_EQ(inst_nt_drv_types(d, has), 0, "rdcuhdu.inf serves no box type");
        CHECK_EQ(d->Ids[find_id(d, "USB\\CLASS_03&SUBCLASS_01")].Type,
                 NTI_T_CHILD, "the HID ids are the devices' own");
        CHECK_EQ(d->Sects[d->Ids[0].Sect].Function, 1, "rdcuhdu is the function driver");
        CHECK_EQ(d->HidPollMs, 10, "rdcuhdu registration poll seed");
        for (i = 0; i < d->IdCount; i++) {
            const NTI_SECT *sec = &d->Sects[d->Ids[i].Sect];
            int j;
            int seeded = 0;
            for (j = 0; j < sec->Count; j++) {
                const NTI_VAL *value = &d->Vals[sec->First + j];
                if (strcmp(value->Name, "RdcUsbHidTouchHoldTime") == 0 &&
                    value->Type == NTI_REG_DWORD && value->Size == 4 &&
                    value->Data[0] == 0x84 && value->Data[1] == 0x03 &&
                    value->Data[2] == 0 && value->Data[3] == 0) {
                    seeded = 1;
                }
            }
            CHECK(seeded, "rdcuhdu per-device touch hold seed");
        }
        CHECK(strcmp(d->Class, "HIDClass") == 0, "class HIDClass");
        memset(ticked, 0, sizeof(ticked));
        (void)inst_nt_drv_filter(d, ticked);
        CHECK(inst_nt_drv_in(d), "no box leaves the minidriver out");
        free(d);
    }
    d = read_real("rdcumscw.inf", "rdcumsc", "rdcumsc.sys", NTI_T_CHILD);
    if (d != NULL) {
        /* Design record 0002, section 9.7, step 5 adds the Realtek readers. */
        static const char *const storageIds[] = {
            "USB\\CLASS_08",
            "USB\\VID_0BDA&PID_0129",
            "USB\\VID_0BDA&PID_0139",
            "USB\\VID_0BDA&PID_0140"
        };
        const int count = sizeof(storageIds) / sizeof(storageIds[0]);

        CHECK_EQ(d->IdCount, count, "rdcumscw.inf: class 08 and three Realtek reader ids");
        CHECK(strcmp(d->Class, "USB") == 0, "class USB");
        memset(ticked, 0, sizeof(ticked));
        (void)inst_nt_drv_filter(d, ticked);
        for (i = 0; i < count; i++) {
            int id = find_id(d, storageIds[i]);
            CHECK(id >= 0, storageIds[i]);
            if (id >= 0) {
                int s = d->Ids[id].Sect;
                CHECK(d->Ids[id].Type == NTI_T_CHILD && d->Ids[id].Kept,
                      "storage id kept as a child");
                CHECK(s >= 0 && s < d->SectCount &&
                          strcmp(d->Sects[s].Name, "RdcuMsc") == 0 &&
                          d->Sects[s].Function == 1,
                      "storage id uses the RdcuMsc function install section");
            }
        }
        CHECK(inst_nt_drv_in(d), "no box leaves the storage driver out");
        free(d);
    }
    d = read_real("rdcuprnw.inf", "rdcuprn", "rdcuprn.sys", NTI_T_CHILD);
    if (d != NULL) {
        CHECK_EQ(d->IdCount, 2, "two printer protocols");
        CHECK(find_id(d, "USB\\CLASS_07&SUBCLASS_01&PROT_01") >= 0 &&
              find_id(d, "USB\\CLASS_07&SUBCLASS_01&PROT_02") >= 0,
              "unidirectional and bidirectional printers");
        CHECK_EQ(d->Sects[d->Ids[0].Sect].Function, 1, "printer function service");
        CHECK_EQ(inst_nt_drv_types(d, has), 0, "printer has no controller box");
        CHECK(strcmp(d->Class, "USB") == 0, "printer USB class");
        memset(ticked, 0, sizeof(ticked));
        (void)inst_nt_drv_filter(d, ticked);
        CHECK(inst_nt_drv_in(d), "printer retained with boxes off");
        CHECK(inst_nt_own_name("rdcuprn.sys"), "owned NT printer image");
        CHECK(!inst_nt_own_name("rdcuprmn.dll"), "NT never owns the 95 monitor");
        free(d);
    }
    d = read_real("rdcuserw.inf", "rdcuser", "rdcuser.sys", NTI_T_CHILD);
    if (d != NULL) {
        char ids[8192];
        size_t n = inst_nt_hwids(d, ids, sizeof(ids));

        CHECK_EQ(d->IdCount, 121, "rdcuserw.inf: one CDC ACM, 74 bridge and 46 split-interface ids");
        CHECK(n > 0, "serial HardwareIds fits the NT Setup readback buffer");
        CHECK_EQ(inst_nt_drv_types(d, has), 0, "rdcuserw.inf serves no box type");
        for (i = 0; i < d->IdCount; i++) {
            const char *id = multi_at(ids, n, i);
            CHECK(d->Ids[i].Type == NTI_T_CHILD, "every serial id is a child");
            CHECK(id != NULL && strcmp(id, d->Ids[i].Id) == 0,
                  "every serial id reaches HardwareIds in models order");
        }
        /* The composite bridges' split interfaces, as the hub drivers name
         * them (src\wdm\ehci\usbdi.c, VidPid: &MI_nn of the function's first
         * interface, two hex digits). */
        CHECK(find_id(d, "USB\\VID_0403&PID_6011&MI_00") >= 0 &&
              find_id(d, "USB\\VID_0403&PID_6011&MI_03") >= 0,
              "the FT4232H's four split interfaces");
        CHECK(find_id(d, "USB\\VID_10C4&PID_EA70&MI_00") >= 0 &&
              find_id(d, "USB\\VID_10C4&PID_EA70&MI_01") >= 0,
              "the CP2105's two split interfaces");
        CHECK(find_id(d, "USB\\VID_10C4&PID_EA71&MI_00") >= 0 &&
              find_id(d, "USB\\VID_10C4&PID_EA71&MI_03") >= 0,
              "the CP2108's four split interfaces");
        CHECK(find_id(d, "USB\\VID_0403&PID_6010&MI_01") >= 0 &&
              find_id(d, "USB\\VID_0403&PID_6048&MI_03") >= 0,
              "split FT2232 and FT4232HA interfaces");
        CHECK(find_id(d, "USB\\VID_04E2&PID_1414&MI_06") >= 0 &&
              find_id(d, "USB\\VID_04E2&PID_1414&MI_01") < 0,
              "Exar functions start at the control interface");
        CHECK(find_id(d, "USB\\VID_9710&PID_7840") >= 0 &&
              find_id(d, "USB\\VID_9710&PID_7840&MI_01") < 0,
              "MosChip ports share the parent hardware id");
        CHECK_EQ(d->Sects[d->Ids[0].Sect].Function, 1, "rdcuser is the function driver");
        CHECK(strcmp(d->Class, "Ports") == 0, "class Ports");
        memset(ticked, 0, sizeof(ticked));
        (void)inst_nt_drv_filter(d, ticked);
        CHECK(inst_nt_drv_in(d), "no box leaves the serial driver out");
        free(d);
    }
}

/* Both imports of the same service keep their own section values. */
static void test_cm_add(void)
{
    NTI_DRV *d = read_real("rdcucmw.inf", "rdcucm", "rdcucm.sys", NTI_T_HOST);
    NTI_INF inf;
    char *text;
    size_t len = 0;
    char f[16][NTI_FIELD];
    char models[1][NTI_FIELD];
    char filterId[NTI_ID];
    int count = 0;
    int before;
    int m;
    int i;
    int ticked[NTI_TYPES];
    const NTI_VAL *v;

    text = read_file(WW_DIR "rdcucmf.inx", &len);
    CHECK(text != NULL, "rdcucmf.inx");
    if (d == NULL || text == NULL) {
        free(d);
        free(text);
        return;
    }
    if (!inst_nt_inf_load(&inf, text, len)) {
        CHECK(0, "filter INF loads");
        free(d);
        free(text);
        return;
    }
    free(text);
    filterId[0] = '\0';
    /* Count the PCI bridge ids in the undecorated models the file names,
     * independently of the driver's raw-id scan and merged tables. */
    m = inst_nt_inf_section(&inf, "Manufacturer");
    for (; m >= 0 && m < inf.Count && inf.Line[m][0] != '['; m++) {
        const char *eq = strchr(inf.Line[m], '=');
        int k;
        if (eq == NULL) {
            continue;
        }
        inst_nt_inf_fields(&inf, eq + 1, models, 1);
        k = inst_nt_inf_section(&inf, models[0]);
        for (; k >= 0 && k < inf.Count && inf.Line[k][0] != '['; k++) {
            int c;
            int j;
            eq = strchr(inf.Line[k], '=');
            if (eq == NULL) {
                continue;
            }
            c = inst_nt_inf_fields(&inf, eq + 1, f, 16);
            for (j = 1; j < c; j++) {
                if (strncmp(f[j], "PCI\\VEN_", 8) == 0 &&
                    strstr(f[j], "&CC_0604") != NULL) {
                    count++;
                    if (filterId[0] == '\0') {
                        strcpy(filterId, f[j]);
                    }
                }
            }
        }
    }
    CHECK(count > 40, "the filter models name more than forty bridge ids");
    before = d->IdCount;
    CHECK(inst_nt_drv_add(&inf, NTI_T_HOST, d), "both connection manager INFs read");
    CHECK_EQ(d->Error, NTI_E_NONE, "the merged read fits every table");
    CHECK_EQ(d->IdCount, before + count, "NHI ids plus the filter's models ids");
    for (i = 0; i < d->IdCount; i++) {
        int sect = d->Ids[i].Sect;
        CHECK_EQ(d->Ids[i].Type, NTI_T_HOST, "every merged id is a host");
        CHECK(sect >= 0, "every merged id has its own INF's section");
        if (sect >= 0) {
            CHECK_EQ(d->Sects[sect].Function, i < before ? 1 : 0,
                     "NHIs name the function driver, filter ids do not");
        }
    }
    i = find_id(d, filterId);
    CHECK(i >= before, "a filter id was appended");
    v = i >= 0 ? find_val(d, d->Ids[i].Sect, "Hardware", "UpperFilters") : NULL;
    CHECK(v != NULL && v->Type == NTI_REG_MULTI_SZ &&
          v->Size == sizeof("rdcucm\0") &&
          memcmp(v->Data, "rdcucm\0", sizeof("rdcucm\0")) == 0,
          "the filter's .HW adds Hardware UpperFilters rdcucm");
    memset(ticked, 0, sizeof(ticked));
    CHECK_EQ(inst_nt_drv_filter(d, ticked), d->IdCount,
             "all merged hosts kept with every box unticked");
    for (i = 0; i < d->IdCount; i++) {
        CHECK(d->Ids[i].Kept, "every merged host stays kept");
    }
    inst_nt_inf_free(&inf);
    free(d);
}

static void test_add_errors(void)
{
    static const char first[] =
        "[Version]\r\nClass=System\r\nClassGUID={A}\r\n"
        "[Manufacturer]\r\nM=Models\r\n"
        "[Models]\r\nA=Shared,PCI\\VEN_1111&DEV_0001\r\n"
        "[Shared.NT.Services]\r\nAddService=rdcucm,2,Svc\r\n";
    static const char *added[] = {
        "[Version]\r\nClass=USB\r\n"
        "[Manufacturer]\r\nM=Models\r\n"
        "[Models]\r\nB=Other,PCI\\VEN_1111&DEV_0002\r\n",
        "[Version]\r\nClass=System\r\n"
        "[Manufacturer]\r\nM=Models\r\n"
        "[Models]\r\nB=Shared,PCI\\VEN_1111&DEV_0002\r\n"
        "[Shared.NT.Services]\r\nAddService=rdcucm,,Svc\r\n",
        "[Version]\r\nClass=System\r\n",
        "[Version]\r\nClass=System\r\nClassGUID={B}\r\n"
        "[Manufacturer]\r\nM=Models\r\n"
        "[Models]\r\nB=Other,PCI\\VEN_1111&DEV_0002\r\n"
    };
    static const int errors[] = {
        NTI_E_CLASS, NTI_E_DUPSECT, NTI_E_NOMODELS, NTI_E_CLASS
    };
    NTI_DRV *d = (NTI_DRV *)malloc(sizeof(NTI_DRV));
    NTI_INF inf;
    int i;

    if (d == NULL) {
        CHECK(0, "memory");
        return;
    }
    for (i = 0; i < (int)(sizeof(added) / sizeof(added[0])); i++) {
        if (!load(&inf, first)) {
            CHECK(0, "first synthetic INF loads");
            break;
        }
        CHECK(inst_nt_drv_read(&inf, "rdcucm", "rdcucm.sys", NTI_T_HOST, d),
              "first synthetic INF read");
        inst_nt_inf_free(&inf);
        if (!load(&inf, added[i])) {
            CHECK(0, "added synthetic INF loads");
            break;
        }
        CHECK(!inst_nt_drv_add(&inf, NTI_T_HOST, d), "added INF rejected");
        CHECK_EQ(d->Error, errors[i], "added INF's error");
        inst_nt_inf_free(&inf);
    }
    free(d);
}

/* ---- the boxes ----------------------------------------------------------- */

static void test_boxes(void)
{
    int rule[NTI_TYPES] = { 1, 1, 1, 1 };
    int tick[NTI_TYPES] = { 0, 0, 0, 0 };
    int untick[NTI_TYPES] = { 0, 0, 0, 0 };
    int carried[NTI_TYPES] = { 1, 1, 1, 1 };
    int out[NTI_TYPES];
    char why[128];

    CHECK(inst_nt_boxes(rule, tick, untick, carried, out, why, sizeof(why)), "the rule's state");
    CHECK(out[0] && out[1] && out[2] && out[3], "every box ticked by the rule");
    /* Question 1435: the UHCI, OHCI and EHCI boxes act as one, so a switch
     * of one is made on all three; the xHCI box is its own. */
    untick[NTI_T_UHCI] = 1;
    CHECK(inst_nt_boxes(rule, tick, untick, carried, out, why, sizeof(why)) &&
          !out[NTI_T_UHCI] && !out[NTI_T_OHCI] && !out[NTI_T_EHCI] &&
          out[NTI_T_XHCI], "/nouhci unticks the three, not xHCI");
    tick[NTI_T_UHCI] = 1;
    CHECK(!inst_nt_boxes(rule, tick, untick, carried, out, why, sizeof(why)) &&
          strcmp(why, "/uhci and /nouhci were both given.") == 0, "both switches of a box refused");
    tick[NTI_T_UHCI] = 0;
    untick[NTI_T_UHCI] = 0;
    carried[NTI_T_XHCI] = 0;
    CHECK(inst_nt_boxes(rule, tick, untick, carried, out, why, sizeof(why)) && !out[NTI_T_XHCI],
          "a type not carried has no box");
    tick[NTI_T_XHCI] = 1;
    CHECK(!inst_nt_boxes(rule, tick, untick, carried, out, why, sizeof(why)) && strstr(why, "/xhci") == why,
          "a tick of a type not carried refused");
    tick[NTI_T_XHCI] = 0;
    carried[NTI_T_XHCI] = 1;
    rule[NTI_T_OHCI] = 0;
    tick[NTI_T_OHCI] = 1;
    CHECK(inst_nt_boxes(rule, tick, untick, carried, out, why, sizeof(why)) &&
          out[NTI_T_UHCI] && out[NTI_T_OHCI] && out[NTI_T_EHCI],
          "/ohci ticks the three over a held type");
    tick[NTI_T_OHCI] = 0;
    /* A tick and an untick of the three together contradict. */
    tick[NTI_T_UHCI] = 1;
    untick[NTI_T_EHCI] = 1;
    CHECK(!inst_nt_boxes(rule, tick, untick, carried, out, why, sizeof(why)) &&
          strcmp(why, "/uhci and /noehci were both given (the UHCI, OHCI "
                 "and EHCI boxes act as one).") == 0,
          "a tick and an untick of the three refused");
    tick[NTI_T_UHCI] = 0;
    untick[NTI_T_EHCI] = 0;
    rule[NTI_T_OHCI] = 1;
    /* The rule's first state: one type held unticks all three, no split. */
    rule[NTI_T_UHCI] = 0;
    CHECK(inst_nt_boxes(rule, tick, untick, carried, out, why, sizeof(why)) &&
          !out[NTI_T_UHCI] && !out[NTI_T_OHCI] && !out[NTI_T_EHCI] &&
          out[NTI_T_XHCI], "one type held by the rule: all three unticked");
    rule[NTI_T_UHCI] = 1;
    /* The xHCI box stays its own beside the three. */
    untick[NTI_T_XHCI] = 1;
    CHECK(inst_nt_boxes(rule, tick, untick, carried, out, why, sizeof(why)) &&
          out[NTI_T_UHCI] && out[NTI_T_OHCI] && out[NTI_T_EHCI] &&
          !out[NTI_T_XHCI], "/noxhci is its own, the three on the rule");
    untick[NTI_T_XHCI] = 0;
    CHECK(strcmp(inst_nt_type_name(NTI_T_XHCI), "xHCI") == 0, "the type's name");
}

/* ---- the reads before any change, the end -------------------------------- */

/* ---- the give-back at an update (design record 0061, section 6.1;
 * questions 1467 and 1471) ------------------------------------------------ */

static void test_gb(void)
{
    NTI_DRV *e = read_real("rdcuehcw.inf", "rdcuehci", "rdcuehci.sys", NTI_T_EHCI);
    NTI_DRV *x = read_real("rdcuxhcw.inf", "rdcuxhci", "rdcuxhci.sys", NTI_T_XHCI);
    NTI_DRV *m = read_real("rdcucmw.inf", "rdcucm", "rdcucm.sys", NTI_T_HOST);
    int boxes[NTI_TYPES];
    int untick[NTI_TYPES];

    if (e == NULL || x == NULL || m == NULL) {
        free(e);
        free(x);
        free(m);
        return;
    }
    memset(boxes, 0, sizeof(boxes));
    memset(untick, 0, sizeof(untick));
    /* /nouhci alone: the three as one (question 1435), so rdcuehci.sys,
     * installed, is taken out; rdcuxhci.sys, its box ticked, stays. */
    untick[NTI_T_UHCI] = 1;
    boxes[NTI_T_XHCI] = 1;
    CHECK_EQ(inst_nt_gb(e, 1, boxes, untick), NTI_GB_OUT, "/nouhci: rdcuehci.sys taken out");
    CHECK_EQ(inst_nt_gb(e, 0, boxes, untick), NTI_GB_NONE, "not installed: nothing to take out");
    CHECK_EQ(inst_nt_gb(x, 1, boxes, untick), NTI_GB_NONE, "the xHCI box ticked: rdcuxhci.sys in the run");
    CHECK_EQ(inst_nt_gb(m, 1, boxes, untick), NTI_GB_NONE, "the connection manager: no box names it");
    /* /noxhci: rdcuxhci.sys alone. */
    memset(untick, 0, sizeof(untick));
    boxes[NTI_T_UHCI] = 1;
    boxes[NTI_T_OHCI] = 1;
    boxes[NTI_T_EHCI] = 1;
    boxes[NTI_T_XHCI] = 0;
    untick[NTI_T_XHCI] = 1;
    CHECK_EQ(inst_nt_gb(x, 1, boxes, untick), NTI_GB_OUT, "/noxhci: rdcuxhci.sys taken out");
    CHECK_EQ(inst_nt_gb(e, 1, boxes, untick), NTI_GB_NONE, "/noxhci: rdcuehci.sys stays");
    /* Question 1467: unticked with no switch of the user's: left. */
    memset(boxes, 0, sizeof(boxes));
    memset(untick, 0, sizeof(untick));
    CHECK_EQ(inst_nt_gb(e, 1, boxes, untick), NTI_GB_LEFT, "unticked by the rule alone: rdcuehci.sys left");
    CHECK_EQ(inst_nt_gb(x, 1, boxes, untick), NTI_GB_LEFT, "unticked by the rule alone: rdcuxhci.sys left");
    untick[NTI_T_XHCI] = 1;
    CHECK_EQ(inst_nt_gb(e, 1, boxes, untick), NTI_GB_LEFT, "/noxhci asks nothing of the three");
    untick[NTI_T_EHCI] = 1;
    CHECK_EQ(inst_nt_gb(e, 1, boxes, untick), NTI_GB_OUT, "/noehci: rdcuehci.sys taken out");
    CHECK_EQ(inst_nt_gb(m, 1, boxes, untick), NTI_GB_NONE, "the connection manager whatever is unticked");
    /* One type of the three ticked keeps the driver in the run: the
     * install's own rewrite leaves the others' ids out. */
    boxes[NTI_T_OHCI] = 1;
    CHECK_EQ(inst_nt_gb(e, 1, boxes, untick), NTI_GB_NONE, "a type of it ticked: in the run");
    /* A driver serving a box type and a host no box names (none of the
     * package's INFs does both): the host keeps it in the run. */
    memset(x, 0, sizeof(*x));
    x->IdCount = 2;
    x->Ids[0].Type = NTI_T_XHCI;
    x->Ids[1].Type = NTI_T_HOST;
    memset(boxes, 0, sizeof(boxes));
    memset(untick, 0, sizeof(untick));
    untick[NTI_T_XHCI] = 1;
    CHECK_EQ(inst_nt_gb(x, 1, boxes, untick), NTI_GB_NONE, "a host beside an unticked type: in the run");
    x->IdCount = 1;
    CHECK_EQ(inst_nt_gb(x, 1, boxes, untick), NTI_GB_OUT, "the same with no host: taken out");
    free(e);
    free(x);
    free(m);
}

static void test_reads(void)
{
    /* Services\<NAME> (question 1321). */
    CHECK_EQ(inst_nt_svc_clash(NTI_ABSENT, NTI_ABSENT, 0, 0), 0, "no key: no clash");
    CHECK_EQ(inst_nt_svc_clash(NTI_PRESENT, NTI_ABSENT, 0, 0), 0, "settings only: no clash");
    CHECK_EQ(inst_nt_svc_clash(NTI_PRESENT, NTI_PRESENT, 4, 4), 0, "Start 4: no clash");
    CHECK_EQ(inst_nt_svc_clash(NTI_PRESENT, NTI_PRESENT, 4, 3), 1, "Start 3: the loader could start it");
    CHECK_EQ(inst_nt_svc_clash(NTI_PRESENT, NTI_PRESENT, 1, 3), 2, "Start not a REG_DWORD: not read");
    CHECK_EQ(inst_nt_svc_clash(NTI_UNREAD, NTI_ABSENT, 0, 0), 2, "the key not read");
    CHECK(inst_nt_svc_value_refused("imagepath") && inst_nt_svc_value_refused("Start") &&
          inst_nt_svc_value_refused("Type"), "the loader's values are never written there");
    CHECK(!inst_nt_svc_value_refused("RdcUsbLogVerbosity"), "a setting may be");
    /* The end (section 6, item 5). */
    CHECK_EQ(inst_nt_restart(NTI_SCM_STOPPED, NTI_PRESENT, 4, 3), 0, "a stopped demand-start host: no restart");
    CHECK_EQ(inst_nt_restart(NTI_SCM_ACTIVE, NTI_PRESENT, 4, 3), 1, "a running demand-start host: restart");
    CHECK_EQ(inst_nt_restart(NTI_SCM_STOPPED, NTI_PRESENT, 4, 1), 1, "Start 1: restart");
    CHECK_EQ(inst_nt_restart(NTI_SCM_STOPPED, NTI_PRESENT, 4, 2), 1, "Start 2: restart");
    CHECK_EQ(inst_nt_restart(NTI_SCM_STOPPED, NTI_PRESENT, 4, 0), 1, "Start 0: restart");
    CHECK_EQ(inst_nt_restart(NTI_SCM_UNREAD, NTI_PRESENT, 4, 3), 1, "the host's state not read: restart");
    CHECK_EQ(inst_nt_restart(NTI_SCM_STOPPED, NTI_UNREAD, 0, 0), 1, "Start not read: restart");
}

static void test_usbd(void)
{
    unsigned long z[4] = { 0, 0, 0, 0 };
    unsigned long p[4] = { 0, 1, 0, 0 };
    unsigned long older[4] = { 0, 0, 9, 9 };
    unsigned long newer[4] = { 0, 2, 0, 0 };
    unsigned long sys[4] = { 4, 3, 0, 1214 };

    CHECK(inst_nt_is_ours("Retro Driver Consortium", "rdcuusbd", "usbd.sys", "rdcuusbd", "usbd.sys"), "ours: all three");
    CHECK(inst_nt_is_ours("retro driver consortium", "RDCUUSBD", "USBD.SYS", "rdcuusbd", "usbd.sys"), "without case");
    CHECK(!inst_nt_is_ours("Microsoft Corporation", "usbd.sys", "usbd.sys", "rdcuusbd", "usbd.sys"), "another maker's");
    CHECK(!inst_nt_is_ours("Retro Driver Consortium", "rdcuusbd", NULL, "rdcuusbd", "usbd.sys"), "a string not read: not ours");
    CHECK(inst_nt_own_name("rdcuhdu.sys") && inst_nt_own_name("hidclass.sys") &&
          inst_nt_own_name("rdcumsc.sys") && inst_nt_own_name("rdcuser.sys"),
          "the class binaries by name");
    CHECK(inst_nt_own_name("RDCUHDU.SYS") && inst_nt_own_name("HIDCLASS.SYS"),
          "without case");
    CHECK(!inst_nt_own_name("rdcuxhci.sys") && !inst_nt_own_name("rdcuehci.sys") &&
          !inst_nt_own_name("rdcucm.sys") && !inst_nt_own_name("usbd.sys") &&
          !inst_nt_own_name(""), "the controllers' and others are not");
    CHECK_EQ(inst_nt_usbd(NTI_ABSENT, 0, z, p), NTI_USBD_COPY, "none there: copied");
    CHECK_EQ(inst_nt_usbd(NTI_PRESENT, 0, sys, p), NTI_USBD_LEAVE, "the supplement's or another's: left");
    CHECK_EQ(inst_nt_usbd(NTI_UNREAD, 1, z, p), NTI_USBD_LEAVE, "not read: left");
    CHECK_EQ(inst_nt_usbd(NTI_PRESENT, 1, older, p), NTI_USBD_REPLACE, "an older build of ours: replaced");
    CHECK_EQ(inst_nt_usbd(NTI_PRESENT, 1, p, p), NTI_USBD_KEEP, "the same build: left");
    CHECK_EQ(inst_nt_usbd(NTI_PRESENT, 1, newer, p), NTI_USBD_KEEP, "a newer build of ours: left");
}

static void test_record(void)
{
    static const char sha[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    char line[512];
    char path[NTI_PATH];
    char s[65];
    unsigned long size = 1;
    int kind = 0;

    CHECK(inst_nt_rec_line(line, sizeof(line), NTI_REC_FILE, "C:\\WINNT\\system32\\drivers\\rdcuxhci.sys", 123456UL, sha),
          "a file's line");
    CHECK(strcmp(line, "file|C:\\WINNT\\system32\\drivers\\rdcuxhci.sys|123456|0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\r\n") == 0,
          "its form");
    CHECK(inst_nt_rec_parse(line, &kind, path, sizeof(path), &size, s) && kind == NTI_REC_FILE &&
          strcmp(path, "C:\\WINNT\\system32\\drivers\\rdcuxhci.sys") == 0 && size == 123456UL && strcmp(s, sha) == 0,
          "read back whole");
    CHECK(inst_nt_rec_line(line, sizeof(line), NTI_REC_KEY, "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Drivers\\rdcuxhci", 0, NULL) &&
          strcmp(line, "key|SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Drivers\\rdcuxhci\r\n") == 0, "a key's line");
    CHECK(inst_nt_rec_parse(line, &kind, path, sizeof(path), &size, s) && kind == NTI_REC_KEY && size == 0, "a key read back");
    CHECK(inst_nt_rec_line(line, sizeof(line), NTI_REC_USBD, "C:\\x\\usbd.sys", 0UL, sha) &&
          inst_nt_rec_parse(line, &kind, path, sizeof(path), &size, s) && kind == NTI_REC_USBD && size == 0,
          "usbd.sys, size 0");
    CHECK(!inst_nt_rec_line(line, sizeof(line), NTI_REC_FILE, "C:\\a|b", 1UL, sha), "a path with '|' refused");
    CHECK(!inst_nt_rec_line(line, sizeof(line), NTI_REC_FILE, "C:\\a", 1UL, "12"), "a short SHA-256 refused");
    CHECK(!inst_nt_rec_line(line, 20, NTI_REC_FILE, "C:\\a", 1UL, sha), "too long for the buffer");
    CHECK(!inst_nt_rec_line(line, sizeof(line), 9, "C:\\a", 1UL, sha), "an unknown kind");
    CHECK(!inst_nt_rec_parse(NTI_REC_HEAD, &kind, path, sizeof(path), &size, s), "the head is not an entry");
    CHECK(!inst_nt_rec_parse("file|C:\\a|12|xyz", &kind, path, sizeof(path), &size, s), "a bad SHA-256 refused");
    CHECK(!inst_nt_rec_parse("file|C:\\a|x|0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef", &kind, path, sizeof(path), &size, s),
          "a bad size refused");
    CHECK(!inst_nt_rec_parse("disk|C:\\a", &kind, path, sizeof(path), &size, s), "an unknown word refused");
    CHECK(!inst_nt_rec_parse("key|", &kind, path, sizeof(path), &size, s), "an empty path refused");
    /* The uninstall's rule (design record 0024, section 9). */
    CHECK_EQ(inst_nt_file_remove(NTI_ABSENT, 1, 5, sha, 0, NULL, 0), NTI_RM_GONE, "gone already");
    CHECK_EQ(inst_nt_file_remove(NTI_PRESENT, 1, 5, sha, 5, sha, 0), NTI_RM_REMOVE, "the bytes recorded: removed");
    CHECK_EQ(inst_nt_file_remove(NTI_PRESENT, 1, 5, sha, 6, sha, 1), NTI_RM_LEAVE, "another size: left, ours or not");
    CHECK_EQ(inst_nt_file_remove(NTI_PRESENT, 1, 5, sha, 5, "f123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef", 1),
             NTI_RM_LEAVE, "other bytes: left (replaced by a real one since)");
    CHECK_EQ(inst_nt_file_remove(NTI_PRESENT, 0, 0, NULL, 5, sha, 1), NTI_RM_REMOVE, "no record, ours: removed");
    CHECK_EQ(inst_nt_file_remove(NTI_PRESENT, 0, 0, NULL, 5, sha, 0), NTI_RM_LEAVE, "no record, not ours: left");
    CHECK_EQ(inst_nt_file_remove(NTI_UNREAD, 1, 5, sha, 5, sha, 1), NTI_RM_LEAVE, "not read: left");
}

/* A record whole or not (the uninstall uses only a whole one), and
 * Windows' renames at its next start. */
static void test_whole(void)
{
    static const char ok2[] =
        NTI_REC_HEAD "\r\n"
        "key|SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Drivers\\rdcuxhci\r\n"
        "file|C:\\WINNT\\system32\\drivers\\rdcuxhci.sys|10|0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\r\n"
        "end|2\r\n";
    static const char head[] = NTI_REC_HEAD "\r\n";
    static const char headEnd[] = NTI_REC_HEAD "\r\nend|0\r\n";
    char t[512];
    char f[32];
    size_t n = strlen(ok2);
    static const char pend[] =
        "\\??\\C:\\WINNT\\system32\\drivers\\a.sys\0"
        "\0"
        "\\??\\C:\\X\\old.txt\0"
        "\\??\\C:\\X\\new.txt\0"
        "\\??\\C:\\WINNT\\system32\\drivers\\usbd.sys\0"
        "\0";

    CHECK(inst_nt_rec_footer(f, sizeof(f), 12) && strcmp(f, "end|12\r\n") == 0, "the footer");
    CHECK(!inst_nt_rec_footer(f, 6, 12), "a footer too long for the buffer");
    CHECK_EQ(inst_nt_rec_whole(ok2, n), 2, "a whole record: its two entries");
    CHECK_EQ(inst_nt_rec_whole(headEnd, strlen(headEnd)), 0, "a whole record of no entry");
    CHECK_EQ(inst_nt_rec_whole(head, strlen(head)), -1, "the head alone: not whole");
    CHECK_EQ(inst_nt_rec_whole(ok2, n - 7), -1, "cut at a line's end before the footer: not whole");
    CHECK_EQ(inst_nt_rec_whole(ok2, n - 2), -1, "the footer without its CR LF: not whole");
    CHECK_EQ(inst_nt_rec_whole(ok2, n - 30), -1, "cut inside an entry: not whole");
    memcpy(t, ok2, n);
    t[60] = '\0';
    CHECK_EQ(inst_nt_rec_whole(t, n), -1, "a NUL byte inside: not whole");
    memcpy(t, ok2, n);
    t[n - 3] = '3';
    CHECK_EQ(inst_nt_rec_whole(t, n), -1, "a footer counting other than its entries: not whole");
    memcpy(t, ok2, n);
    t[0] = 'X';
    CHECK_EQ(inst_nt_rec_whole(t, n), -1, "another head: not whole");
    memcpy(t, ok2, n);
    memcpy(t + n, "key|X\r\n", 7);
    CHECK_EQ(inst_nt_rec_whole(t, n + 7), -1, "a line after the footer: not whole");
    CHECK_EQ(inst_nt_rec_whole("", 0), -1, "empty: not whole");
    CHECK(inst_nt_pending(pend, sizeof(pend), "c:\\winnt\\system32\\drivers\\a.sys"), "a delete pending, without case");
    CHECK(inst_nt_pending(pend, sizeof(pend), "C:\\WINNT\\system32\\drivers\\usbd.sys"),
          "a source after a delete and a rename is still read");
    CHECK(inst_nt_pending(pend, sizeof(pend), "C:\\X\\old.txt"), "a rename's source");
    CHECK(!inst_nt_pending(pend, sizeof(pend), "C:\\X\\new.txt"), "a rename's target is not a source");
    CHECK(!inst_nt_pending(pend, sizeof(pend), "C:\\WINNT\\system32\\drivers\\rdcuxhci.sys"), "a file not named");
    CHECK(!inst_nt_pending("", 1, "C:\\X\\old.txt"), "an empty list");
}

/* Question 1322's carry-forward: an install in folder A, then an update
 * into folder B (/to) with the EHCI driver left out, then the uninstall
 * through B's record, which must still name everything A's install put
 * there. */
#define DRV "C:\\WINNT\\system32\\drivers\\"
#define XK "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Drivers\\rdcuxhci"
#define EK "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Drivers\\rdcuehci"
static const char shaA[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
static const char shaB[] = "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";
static const char shaE[] = "eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee";

/* The record as written: text and its footer. */
static size_t finish(char *text, size_t cap)
{
    char f[32];

    if (!inst_nt_rec_footer(f, sizeof(f), inst_nt_rec_text_count(text)) ||
        strlen(text) + strlen(f) >= cap) {
        return 0;
    }
    strcat(text, f);
    return strlen(text);
}

static int has(const char *text, const char *path, const char *sha)
{
    int kind;
    unsigned long size;
    char s[65];

    if (!inst_nt_rec_text_find(text, path, &kind, &size, s)) {
        return 0;
    }
    return sha == NULL || strcmp(s, sha) == 0;
}

static void test_carry(void)
{
    char a[4096];
    char b[4096];
    char c[4096];
    char small[200];
    size_t na;
    size_t nb;
    int n;

    /* The install in A: both drivers. */
    strcpy(a, NTI_REC_HEAD "\r\n");
    CHECK(inst_nt_rec_text_add(a, sizeof(a), NTI_REC_FILE, DRV "rdcuxhci.sys", 10, shaA) &&
          inst_nt_rec_text_add(a, sizeof(a), NTI_REC_FILE, DRV "rdcuehci.sys", 11, shaE) &&
          inst_nt_rec_text_add(a, sizeof(a), NTI_REC_KEY, XK, 0, NULL) &&
          inst_nt_rec_text_add(a, sizeof(a), NTI_REC_KEY, EK, 0, NULL) &&
          inst_nt_rec_text_add(a, sizeof(a), NTI_REC_INF, "C:\\A\\rdcuxhcw.inf", 5, shaA) &&
          inst_nt_rec_text_add(a, sizeof(a), NTI_REC_INF, "C:\\A\\rdcuehcw.inf", 6, shaE),
          "A's record made");
    CHECK_EQ(inst_nt_rec_text_count(a), 6, "six entries in A");
    na = finish(a, sizeof(a));
    CHECK_EQ(inst_nt_rec_whole(a, na), 6, "A's record is whole");
    /* The update into B, EHCI left out, as the plan picks its folders:
     * InstallDir names A, /to names B; B starts from the registered
     * folder's record, and B has none of its own. */
    {
        char dir[64];
        char prev[64];
        int carryDir = -1;
        int steps[16];
        int ns = inst_nt_install_steps(steps, 16);
        int k;
        int rec = -1;
        int idir = -1;
        CHECK(inst_nt_folders("C:\\B", "C:\\A", "C:\\RDCUSB", dir, sizeof(dir), prev, sizeof(prev), &carryDir),
              "the folders of the update");
        CHECK(strcmp(dir, "C:\\B") == 0 && strcmp(prev, "C:\\A") == 0 && carryDir == 1,
              "/to B: the install folder B, A's record carried first, then any of B's");
        strcpy(b, NTI_REC_HEAD "\r\n");
        n = inst_nt_rec_carry(b, sizeof(b), prev[0] != '\0' ? a : NULL, prev[0] != '\0' ? na : 0,
                              NULL, 0);
        CHECK_EQ(n, 6, "every entry of A carried");
        /* The record is saved in B before InstallDir names B, and no step
         * removes A's record (question 1322). */
        for (k = 0; k < ns; k++) {
            if (steps[k] == NTI_ST_RECORD && rec < 0) {
                rec = k;
            }
            if (steps[k] == NTI_ST_INSTALLDIR) {
                idir = k;
            }
        }
        CHECK(ns > 0 && steps[0] == NTI_ST_FOLDER, "the folder first");
        CHECK(rec >= 0 && idir > rec, "the record saved before InstallDir changes");
        CHECK(idir >= 0 && idir < ns - 1, "InstallDir before the files and keys");
        CHECK(steps[ns - 1] == NTI_ST_RECORD_END, "the record saved last");
        CHECK_EQ(inst_nt_install_steps(steps, 4), 0, "a list too short for the steps: none");
        /* The other choices of the plan. */
        CHECK(inst_nt_folders("c:\\a", "C:\\A", "C:\\RDCUSB", dir, sizeof(dir), prev, sizeof(prev), &carryDir) &&
              carryDir == 0 && strcmp(prev, "C:\\A") == 0, "/to the registered folder: its record once");
        CHECK(inst_nt_folders("", "C:\\A", "C:\\RDCUSB", dir, sizeof(dir), prev, sizeof(prev), &carryDir) &&
              strcmp(dir, "C:\\A") == 0 && carryDir == 0, "no /to: the registered folder");
        CHECK(inst_nt_folders(NULL, "", "C:\\RDCUSB", dir, sizeof(dir), prev, sizeof(prev), &carryDir) &&
              strcmp(dir, "C:\\RDCUSB") == 0 && prev[0] == '\0' && carryDir == 1, "a first install: the default");
        CHECK(!inst_nt_folders("C:\\A-FOLDER-NAME-TOO-LONG", "", "C:\\D", dir, 8, prev, sizeof(prev), &carryDir),
              "a name too long refused");
    }
    CHECK(inst_nt_rec_text_add(b, sizeof(b), NTI_REC_FILE, DRV "RDCUXHCI.SYS", 12, shaB) &&
          inst_nt_rec_text_add(b, sizeof(b), NTI_REC_KEY, XK, 0, NULL) &&
          inst_nt_rec_text_add(b, sizeof(b), NTI_REC_INF, "C:\\B\\rdcuxhcw.inf", 5, shaB),
          "B's own entries added");
    CHECK_EQ(inst_nt_rec_text_count(b), 7, "seven entries: the same path once, without case");
    nb = finish(b, sizeof(b));
    /* The uninstall through B: everything A put there is still named. */
    CHECK_EQ(inst_nt_rec_whole(b, nb), 7, "B's record is whole");
    CHECK(has(b, DRV "rdcuehci.sys", shaE), "the driver the update left out: its image still listed");
    CHECK(has(b, EK, NULL), "and its key");
    CHECK(has(b, "C:\\A\\rdcuxhcw.inf", shaA) && has(b, "C:\\A\\rdcuehcw.inf", shaE), "A's INFs still listed");
    CHECK(has(b, DRV "rdcuxhci.sys", shaB), "the updated image with the new bytes");
    CHECK(has(b, "C:\\B\\rdcuxhcw.inf", shaB), "B's INF");
    /* A record of B's own is taken after A's: its entries win. */
    strcpy(c, NTI_REC_HEAD "\r\n");
    n = inst_nt_rec_carry(c, sizeof(c), a, na, b, nb);
    CHECK_EQ(n, 13, "both records taken, entry by entry");
    CHECK(has(c, DRV "rdcuxhci.sys", shaB), "the later record's entry stands");
    CHECK_EQ(inst_nt_rec_text_count(c), 7, "each path once");
    /* Refusals: a record not whole, no room; the text then unchanged. */
    strcpy(c, NTI_REC_HEAD "\r\n");
    CHECK_EQ(inst_nt_rec_carry(c, sizeof(c), a, na - 2, NULL, 0), -1, "A cut short: refused");
    CHECK(strcmp(c, NTI_REC_HEAD "\r\n") == 0, "and nothing taken");
    CHECK_EQ(inst_nt_rec_carry(c, sizeof(c), a, na, b, nb - 3), -1, "B cut short: refused");
    CHECK(strcmp(c, NTI_REC_HEAD "\r\n") == 0, "and nothing of A kept either");
    strcpy(small, NTI_REC_HEAD "\r\n");
    CHECK_EQ(inst_nt_rec_carry(small, sizeof(small), a, na, NULL, 0), -1, "no room: refused");
    CHECK(strcmp(small, NTI_REC_HEAD "\r\n") == 0, "and the text unchanged");
    CHECK_EQ(inst_nt_rec_carry(c, sizeof(c), NULL, 0, NULL, 0), 0, "no earlier record: nothing taken");
    /* Updates through twenty folders: more than 64 entries, every one
     * carried and the record still whole (the uninstall takes as many as
     * the footer counts). */
    {
        static char big[16384];
        static char next[16384];
        char inf[64];
        size_t nbig;
        int k;
        strcpy(big, NTI_REC_HEAD "\r\n");
        CHECK(inst_nt_rec_text_add(big, sizeof(big), NTI_REC_KEY, XK, 0, NULL) &&
              inst_nt_rec_text_add(big, sizeof(big), NTI_REC_KEY, EK, 0, NULL), "the keys");
        for (k = 0; k < 22; k++) {
            sprintf(inf, "C:\\F%02d\\rdcuxhcw.inf", k);
            strcpy(next, NTI_REC_HEAD "\r\n");
            nbig = finish(big, sizeof(big));
            if (inst_nt_rec_carry(next, sizeof(next), big, nbig, NULL, 0) < 0) {
                break;
            }
            sprintf(inf, "C:\\F%02d\\rdcuxhcw.inf", k);
            if (!inst_nt_rec_text_add(next, sizeof(next), NTI_REC_INF, inf, 5, shaA)) {
                break;
            }
            sprintf(inf, "C:\\F%02d\\rdcuehcw.inf", k);
            if (!inst_nt_rec_text_add(next, sizeof(next), NTI_REC_INF, inf, 6, shaE)) {
                break;
            }
            sprintf(inf, "C:\\F%02d\\rdcucmw.inf", k);
            if (!inst_nt_rec_text_add(next, sizeof(next), NTI_REC_INF, inf, 7, shaB)) {
                break;
            }
            strcpy(big, next);
        }
        CHECK_EQ(k, 22, "twenty-two updates, each carried whole");
        CHECK_EQ(inst_nt_rec_text_count(big), 68, "68 entries");
        nbig = finish(big, sizeof(big));
        CHECK_EQ(inst_nt_rec_whole(big, nbig), 68, "the record of 68 entries is whole");
        CHECK(has(big, "C:\\F00\\rdcuxhcw.inf", shaA) && has(big, "C:\\F21\\rdcucmw.inf", shaB),
              "the first folder's INF and the last's");
    }
    /* text_add: a refused line leaves the text as it was. */
    strcpy(c, NTI_REC_HEAD "\r\n");
    CHECK(!inst_nt_rec_text_add(c, sizeof(c), NTI_REC_FILE, "C:\\a|b", 1, shaA), "a path with '|' refused");
    CHECK(!inst_nt_rec_text_add(c, 40, NTI_REC_FILE, "C:\\x", 1, shaA), "no room refused");
    CHECK(strcmp(c, NTI_REC_HEAD "\r\n") == 0, "the text unchanged by both");
}

static void test_root(void)
{
    char r[64];

    CHECK(inst_nt_pkg_root("D:\\PKG\\TOOLS\\RDCUINST\\RDCUINST.EXE", r, sizeof(r)) && strcmp(r, "D:\\PKG") == 0,
          "the root from tools\\rdcuinst, without case");
    CHECK(!inst_nt_pkg_root("D:\\PKG\\RDCUINST.EXE", r, sizeof(r)), "not in tools\\rdcuinst");
    CHECK(!inst_nt_pkg_root("D:\\PKG\\xtools\\rdcuinst\\RDCUINST.EXE", r, sizeof(r)),
          "a folder whose name only ends in tools");
    CHECK(!inst_nt_pkg_root("RDCUINST.EXE", r, sizeof(r)), "no folder");
    CHECK(!inst_nt_pkg_root("D:\\A-LONG-PACKAGE-FOLDER\\tools\\rdcuinst\\X.EXE", r, 8), "too long for the buffer");
}

/* Design record 0002, section 8.14: ConnectMultiplePorts (questions 1758
 * and 1759). */
static void test_cmp(void)
{
    CHECK_EQ(inst_nt_cmp_write(0, 0UL, 0UL), 1, "not there: written");
    CHECK_EQ(inst_nt_cmp_write(-1, 0UL, 0UL), 1, "not read: written");
    CHECK_EQ(inst_nt_cmp_write(1, NTI_REG_DWORD, 0UL), 1, "0: written");
    CHECK_EQ(inst_nt_cmp_write(1, NTI_REG_DWORD, 2UL), 1, "2: written");
    CHECK_EQ(inst_nt_cmp_write(1, 1UL, 1UL), 1, "not a DWORD: written");
    CHECK_EQ(inst_nt_cmp_write(1, NTI_REG_DWORD, 1UL), 0, "1: left");
    CHECK(strcmp(NTI_CMP_KBD, "SYSTEM\\CurrentControlSet\\Services\\"
                 "Kbdclass\\Parameters") == 0, "the keyboard's key");
    CHECK(strcmp(NTI_CMP_MOU, "SYSTEM\\CurrentControlSet\\Services\\"
                 "Mouclass\\Parameters") == 0, "the mouse's key");
}

static void test_boot_systems(void)
{
    static const char *const names[] = {
        "nt31", "nt35", "nt351", "nt4", "w2k", "xp", "w2003", "xpx64", "w2003x64",
        "nt31-xhci", "nt35-xhci", "nt351-xhci", "nt4-xhci"
    };
    char system[32], err[256];
    char *args[] = { "setup", "/boot:disk", NULL, "/bootmedia:folder", "/bootdst:E:\\", "/list" };
    INST_OPTS opts;
    unsigned i;

    args[2] = system;
    CHECK(INST_BOOT_SYSTEMS == sizeof(names) / sizeof(names[0]), "all 13 boot system names are carried");
    for (i = 0; i < sizeof(names) / sizeof(names[0]) && i < INST_BOOT_SYSTEMS; i++) {
        CHECK(!strcmp(inst_boot_systems[i], names[i]), "boot system name matches its target slot");
        strcpy(system, "/bootsys:");
        strcat(system, names[i]);
        CHECK(inst_parse_args(6, args, &opts, err, sizeof(err)) == 0 &&
              opts.Boot.Operation == INST_BOOT_DISK && opts.Boot.System == (int)i + 1 &&
              opts.Boot.Medium == INST_BOOT_FOLDER, "boot system switch selects the expected target");
    }
    strcpy(system, "/bootsys:xp-xhci");
    CHECK(inst_parse_args(6, args, &opts, err, sizeof(err)) != 0, "unknown xHCI target is refused");
}

/* A system installed from the NT driver disk (question 1696; design record
 * 0068, section 6): the installed piece's file, and what the uninstall
 * keeps. */
static void test_boot(void)
{
    char r[96];

    CHECK(inst_nt_boot_source("C:\\PKG", 3, 10, r, sizeof(r)) &&
              strcmp(r, "C:\\PKG\\BOOT\\CONVERT\\NT\\RDCUBOOT.SYS") == 0,
          "NT 3.1 takes the full conversion boot piece");
    CHECK(inst_nt_boot_source("D:\\", 3, 50, r, sizeof(r)) &&
              strcmp(r, "D:\\BOOT\\CONVERT\\NT\\RDCUBOOT.SYS") == 0,
          "NT 3.5 takes the full conversion boot piece from a drive root");
    CHECK(inst_nt_boot_source("C:\\PKG", 3, 51, r, sizeof(r)) &&
              strcmp(r, "C:\\PKG\\BOOT\\CONVERT\\NT\\RDCUBOOT.SYS") == 0,
          "NT 3.51 takes the full conversion boot piece");
    CHECK(inst_nt_boot_source("C:\\PKG", 4, 0, r, sizeof(r)) &&
              strcmp(r, "C:\\PKG\\BOOT\\CONVERT\\NT\\RDCUBOOT.SYS") == 0,
          "NT 4.0 takes the full conversion boot piece");
    CHECK(!inst_nt_boot_source("C:\\PKG", 5, 0, r, sizeof(r)) &&
              !inst_nt_boot_source("C:\\PKG", 4, 0, r, 12),
          "an unsupported version or a short buffer cannot select a source");

    CHECK(inst_nt_boot_path("System32\\DRIVERS\\rdcuboot.sys", "C:\\WINNT", r, sizeof(r)) &&
              strcmp(r, "C:\\WINNT\\System32\\DRIVERS\\rdcuboot.sys") == 0,
          "a path relative to the Windows folder, as Setup writes one");
    CHECK(inst_nt_boot_path("\\SystemRoot\\System32\\drivers\\RDCUBOOT.SYS", "C:\\WINNT", r, sizeof(r)) &&
              strcmp(r, "C:\\WINNT\\System32\\drivers\\RDCUBOOT.SYS") == 0,
          "\\SystemRoot\\, the name without case");
    CHECK(inst_nt_boot_path("%SystemRoot%\\System32\\drivers\\rdcuboot.sys", "D:\\NT40", r, sizeof(r)) &&
              strcmp(r, "D:\\NT40\\System32\\drivers\\rdcuboot.sys") == 0,
          "%SystemRoot%\\");
    CHECK(inst_nt_boot_path("", "C:\\WINNT", r, sizeof(r)) &&
              strcmp(r, "C:\\WINNT\\System32\\drivers\\rdcuboot.sys") == 0,
          "no ImagePath: System32\\drivers");
    CHECK(!inst_nt_boot_path("C:\\elsewhere\\rdcuboot.sys", "C:\\WINNT", r, sizeof(r)), "a drive path refused");
    CHECK(!inst_nt_boot_path("\\??\\A:\\rdcuboot.sys", "C:\\WINNT", r, sizeof(r)), "a device path refused");
    CHECK(!inst_nt_boot_path("System32\\drivers\\other.sys", "C:\\WINNT", r, sizeof(r)), "another file's name refused");
    CHECK(!inst_nt_boot_path("System32\\..\\..\\rdcuboot.sys", "C:\\WINNT", r, sizeof(r)), "a '..' part refused");
    CHECK(!inst_nt_boot_path("System32\\drivers\\rdcuboot.sys", "", r, sizeof(r)), "no Windows folder refused");
    CHECK(!inst_nt_boot_path("System32\\drivers\\rdcuboot.sys", "C:\\WINNT", r, 20), "no room refused");
    CHECK(inst_nt_boot_keeps(1, NTI_REC_KEY), "the hosted drivers' keys kept on such a system");
    CHECK(!inst_nt_boot_keeps(1, NTI_REC_FILE) && !inst_nt_boot_keeps(1, NTI_REC_INF) &&
              !inst_nt_boot_keeps(1, NTI_REC_USBD),
          "its files, INFs and usbd.sys taken by the usual rules");
    CHECK(!inst_nt_boot_keeps(0, NTI_REC_KEY), "on any other system the keys go");
    CHECK(inst_nt_boot_keeps(1, NTI_REC_SET),
          "the machine-wide setting values kept on such a system too");
    CHECK(!inst_nt_boot_keeps(0, NTI_REC_SET),
          "on any other system the setting values go");
}

/* ---- the value gate on the older systems (task 19.4) ---------------------- */

static void env_set(INST_ENV *e, int nt, INST_U32 major, INST_U32 minor)
{
    memset(e, 0, sizeof(*e));
    e->Nt = nt;
    e->Major = major;
    e->Minor = minor;
    e->Arch = INST_ARCH_X86;
}

static void test_set_gate(void)
{
    INST_ENV env;
    int imod = inst_value_find("RdcUsbXhciImodInterval250ns");   /* ANY_XHCI */
    int logv = inst_value_find("RdcUsbLogVerbosity");            /* ANY_XHCI */
    int cmmode = inst_value_find("RdcUsbCmMode");                /* CM */
    int sil = inst_value_find("RdcUsbSilentInstall");            /* 9X_XHCI */
    int keepbot = inst_value_find("RdcUsbResumeKeepBot");        /* NT_XHCI */
    int psw = inst_value_find("RdcUsbIntelPortSwitch");          /* PSW */
    int pirq = inst_value_find("RdcUsbIntelIrqRoute");           /* PIRQ */
    int msi = inst_value_find("RdcUsbMsiStrategy");              /* NT5_XHCI */
    int mark = inst_value_find("RdcUsbMarkRestart");             /* MARK */
    int mode = inst_value_find("RdcUsbInterruptMode");           /* ANY_XHCI */
    int isa = inst_value_find("RdcUsbMsiIsaIrq");                /* NT5_XHCI */
    int share = inst_value_find("RdcUsbMsiShare");               /* NT5_XHCI */
    int pools = inst_value_find("RdcUsbMsiPools");               /* NT5X86_XHCI */
    int route = inst_value_find("RdcUsbIntelNoRouteIrq");        /* NOROUTE */
    int i;

    CHECK(imod >= 0 && logv >= 0 && cmmode >= 0 && sil >= 0 && keepbot >= 0 &&
              psw >= 0 && pirq >= 0 && msi >= 0 && mark >= 0 && mode >= 0 &&
              isa >= 0 && share >= 0 && pools >= 0 && route >= 0,
          "the gate's rows are all in the table");
    if (imod < 0 || logv < 0 || cmmode < 0 || sil < 0 || keepbot < 0 ||
        psw < 0 || pirq < 0 || msi < 0 || mark < 0 || mode < 0 ||
        isa < 0 || share < 0 || pools < 0 || route < 0) {
        return;
    }
    /* The older systems: Windows 95 and each of NT 3.1 to 4.0. */
    for (i = 0; i < 5; i++) {
        static const int nt[] = { 0, 1, 1, 1, 1 };
        static const INST_U32 major[] = { 4, 3, 3, 3, 4 };
        static const INST_U32 minor[] = { 0, 10, 50, 51, 0 };
        env_set(&env, nt[i], major[i], minor[i]);
        CHECK(inst_env_older(&env), "the older env reads as older");
        CHECK(inst_value_allowed(imod, &env, 160UL), "rdcuxhci's row applies");
        CHECK(inst_value_allowed(logv, &env, 1UL), "the log level applies");
        CHECK(inst_value_allowed(cmmode, &env, 1UL),
              "the connection manager's row applies on both older routes");
        /* The xHCI driver reads these on every system it runs, the older
         * ones included (rdcu_hcd_ctl.c); the silent-install row is read on
         * the VMM systems (Windows 95) alone. */
        CHECK(inst_value_allowed(keepbot, &env, 1UL),
              "the keep-the-drive row is read there");
        CHECK(inst_value_allowed(sil, &env, 1UL) == (nt[i] == 0),
              nt[i] ? "the silent-install row is refused on NT" :
                      "the silent-install row is read on 95");
        CHECK(inst_value_allowed(psw, &env, 1UL),
              "the port-switch row is read there");
        CHECK(inst_value_allowed(pirq, &env, 1UL),
              "the interrupt-route row is read there");
        /* Interrupt mode 4 and the two values it goes by, on NT alone. */
        CHECK(inst_value_allowed(mode, &env, 2UL), "polling applies");
        CHECK_EQ(inst_value_allowed(mode, &env, 4UL), nt[i], "mode 4 on NT alone");
        CHECK(!inst_value_allowed(mode, &env, 3UL) && !inst_value_allowed(mode, &env, 5UL),
              "Windows' own message is refused, and a value outside the row");
        CHECK_EQ(inst_value_allowed(msi, &env, 1UL), nt[i], "its strategy on NT alone");
        CHECK(!inst_value_allowed(msi, &env, 2UL), "a strategy there is not");
        CHECK_EQ(inst_value_allowed(isa, &env, 5UL), nt[i], "its IRQ on NT alone");
        CHECK(!inst_value_allowed(isa, &env, 24UL) && !inst_value_allowed(isa, &env, 12UL),
              "an input above 23 and an IRQ outside the row are refused");
        CHECK(!inst_value_allowed(share, &env, 1UL) && !inst_value_allowed(pools, &env, 1UL) &&
                  !inst_value_allowed(route, &env, 1UL),
              "the rows the driver does not go by there are refused");
        CHECK(!inst_value_allowed(mark, &env, 1UL),
              "the mark service's row is refused");
    }
    /* 98 SE, ME and 2000 and later are not older: the gate is off. */
    env_set(&env, 0, 4, 10);
    CHECK(!inst_env_older(&env), "98 SE is not one of the older systems");
    env_set(&env, 0, 4, 90);
    CHECK(!inst_env_older(&env), "ME is not one of the older systems");
    env_set(&env, 1, 5, 0);
    CHECK(!inst_env_older(&env), "2000 is not one of the older systems");
    CHECK(inst_value_allowed(keepbot, &env, 1UL),
          "the keep-the-drive row is allowed on 2000 itself");
    CHECK(inst_value_allowed(mode, &env, 4UL) && inst_value_allowed(isa, &env, 24UL),
          "2000 takes mode 4 and an input above 23");
    env_set(&env, 1, 6, 0);
    CHECK(!inst_value_allowed(mode, &env, 4UL), "Vista does not take mode 4");
    env_set(&env, 0, 4, 10);
    CHECK(!inst_value_allowed(mode, &env, 4UL), "98 SE does not either");
}

static void test_set_rec(void)
{
    char path[NTI_PATH];
    char line[NTI_REC_LINE];
    char rec[512];
    unsigned char data[NTI_DATA];
    unsigned long type = 0;
    unsigned long size = 0;
    int kind;
    char sha[65];
    static const unsigned char dword[] = { 0x02, 0x00, 0x00, 0x00 };

    CHECK(inst_nt_set_key("RdcUsbInterruptMode", path, sizeof(path)) &&
              strcmp(path, "SYSTEM\\CurrentControlSet\\Services\\RdcUsb\\"
                           "RdcUsbInterruptMode") == 0,
          "the setting value's full path");
    CHECK(!inst_nt_set_key("", path, sizeof(path)), "an empty name refused");
    CHECK(inst_nt_set_line(line, sizeof(line), path, NTI_REG_DWORD, 4, dword) &&
              strcmp(line, "set|SYSTEM\\CurrentControlSet\\Services\\RdcUsb\\"
                           "RdcUsbInterruptMode|4|4|02000000\r\n") == 0,
          "a set| line, its value path, type, size and bytes");
    CHECK(inst_nt_set_parse(line, path, sizeof(path), &type, &size, data,
                            sizeof(data)) &&
              type == NTI_REG_DWORD && size == 4 &&
              memcmp(data, dword, 4) == 0 &&
              strcmp(path, "SYSTEM\\CurrentControlSet\\Services\\RdcUsb\\"
                           "RdcUsbInterruptMode") == 0,
          "the set| line read back whole");
    CHECK(inst_nt_rec_parse(line, &kind, path, sizeof(path), &size, sha) &&
              kind == NTI_REC_SET && size == 4,
          "the set| line parsed as a record entry");
    strcpy(rec, NTI_REC_HEAD "\r\n");
    CHECK(inst_nt_rec_set_add(rec, sizeof(rec), path, NTI_REG_DWORD, 4, dword),
          "the set| entry added to a record");
    CHECK(inst_nt_rec_set_add(rec, sizeof(rec), path, NTI_REG_DWORD, 4, dword) &&
              inst_nt_rec_text_count(rec) == 1,
          "the same value recorded once");
    CHECK(inst_nt_rec_text_find(rec, path, &kind, &size, sha) &&
              kind == NTI_REC_SET && size == 4,
          "the set| entry found by its path");
}

/* ---- the update's recorded /set values (task 19.4) ------------------------ */

/* Record 0077, section 2.5: the same fast-mode setting on every older
 * system, including its bytes collected for the next install. */
static void test_fast_poll(void)
{
    static const int nt[] = { 0, 1, 1, 1, 1 };
    static const INST_U32 major[] = { 4, 3, 3, 3, 4 };
    static const INST_U32 minor[] = { 0, 10, 50, 51, 0 };
    static const INST_U32 mode[] = { 0, 2, 3, 4 };
    int idx = inst_value_find("RdcUsbFastPollFsLs");
    INST_ENV env;
    char path[NTI_PATH];
    char rec[1024];
    NTI_VAL val;
    unsigned char data[4];
    int i;
    int j;

    CHECK(idx >= 0, "the fast-mode setting is present");
    if (idx < 0) {
        return;
    }
    CHECK_EQ(instValues[idx].Loc, INST_LOC_MW, "fast mode is machine wide");
    CHECK(inst_nt_set_key(instValues[idx].Name, path, sizeof(path)),
          "the setting has a record path");
    CHECK(strcmp(path, "SYSTEM\\CurrentControlSet\\Services\\RdcUsb\\"
                       "RdcUsbFastPollFsLs") == 0,
          "the fast-mode path is the HCD's machine-wide key");
    for (i = 0; i < 5; i++) {
        env_set(&env, nt[i], major[i], minor[i]);
        for (j = 0; j < 4; j++) {
            CHECK(inst_value_allowed(idx, &env, mode[j]),
                  "each older system accepts off and modes 2, 3 and 4");
            data[0] = (unsigned char)mode[j];
            data[1] = data[2] = data[3] = 0;
            strcpy(rec, NTI_REC_HEAD "\r\n");
            CHECK(inst_nt_rec_set_add(rec, sizeof(rec), path,
                                      NTI_REG_DWORD, 4, data),
                  "the selected mode is recorded");
            memset(&val, 0, sizeof(val));
            CHECK_EQ(inst_nt_rec_set_collect(rec, &val, 1), 1,
                     "the mode is collected for the update");
            CHECK(strcmp(val.Name, instValues[idx].Name) == 0 &&
                      val.Type == NTI_REG_DWORD && val.Size == 4 &&
                      memcmp(val.Data, data, 4) == 0,
                  "the update keeps the selected mode's name, type and bytes");
        }
        CHECK(!inst_value_allowed(idx, &env, 1), "1 is off, not an offered mode");
        CHECK(!inst_value_allowed(idx, &env, 5), "an unknown mode is refused");
    }
}

/* What an update re-applies and /defaults clears: the record's set| entries,
 * collected whole, and their carry-forward. */
static void test_set_apply(void)
{
    static const char verb[] =
        "SYSTEM\\CurrentControlSet\\Services\\RdcUsb\\RdcUsbLogVerbosity";
    static const unsigned char dword[] = { 0x01, 0x00, 0x00, 0x00 };
    char rec[8192];
    NTI_VAL vals[8];
    int n;
    int kind;
    unsigned long size;
    char sha[65];

    strcpy(rec, NTI_REC_HEAD "\r\n");
    CHECK(inst_nt_rec_set_add(rec, sizeof(rec), verb, NTI_REG_DWORD, 4, dword),
          "a recorded /set value into the record");
    CHECK(inst_nt_rec_set_add(rec, sizeof(rec), verb, NTI_REG_DWORD, 4, dword) &&
              inst_nt_rec_text_count(rec) == 1, "the same value once");
    memset(vals, 0, sizeof(vals));
    n = inst_nt_rec_set_collect(rec, vals, 8);
    CHECK_EQ(n, 1, "one /set value collected for the re-apply");
    CHECK(n == 1 && strcmp(vals[0].Name, "RdcUsbLogVerbosity") == 0 &&
              vals[0].Type == NTI_REG_DWORD && vals[0].Size == 4 &&
              memcmp(vals[0].Data, dword, 4) == 0,
          "the collected value is the saved one");
    /* /defaults clears the recorded list, so a later update finds none. */
    inst_nt_rec_set_drop_all(rec);
    CHECK_EQ(inst_nt_rec_text_count(rec), 0, "/defaults clears the recorded "
              "/set list");
    /* A failed save's entry is taken out by its exact path. */
    CHECK(inst_nt_rec_set_add(rec, sizeof(rec), verb, NTI_REG_DWORD, 4, dword),
          "the value recorded again");
    inst_nt_rec_text_drop(rec, verb);
    CHECK_EQ(inst_nt_rec_text_count(rec), 0, "the entry taken out by path");
    /* The whole record with a recorded value, and its carry-forward: the
     * record an interrupted run saved is taken up by the next run. */
    {
        char whole[8192];
        char carried[8192];
        size_t nw;
        int c;
        strcpy(whole, NTI_REC_HEAD "\r\n");
        CHECK(inst_nt_rec_set_add(whole, sizeof(whole), verb, NTI_REG_DWORD,
                                  4, dword), "a record with a recorded value");
        nw = finish(whole, sizeof(whole));
        CHECK_EQ(inst_nt_rec_whole(whole, nw), 1, "a whole record of one "
              "recorded value");
        strcpy(carried, NTI_REC_HEAD "\r\n");
        c = inst_nt_rec_carry(carried, sizeof(carried), whole, nw, NULL, 0);
        CHECK_EQ(c, 1, "the recorded value carried into the next run's "
              "record");
        CHECK(inst_nt_rec_text_find(carried, verb, &kind, &size, sha) &&
              kind == NTI_REC_SET, "and still a set| entry there");
    }
}

/* ---- the 16-setting limit and the save that fails (task 19.4) ------------- */

/* A save through inst_nt_rec_set_put's callback: always fails / succeeds. */
static int save_fail(void *ctx)
{
    (void)ctx;
    return 0;
}

static int save_ok(void *ctx)
{
    (void)ctx;
    return 1;
}

/* The record refuses a 17th distinct setting across successive runs, but a
 * recorded one is replaced, and every entry is counted and collected. */
static void test_set_limit(void)
{
    static const unsigned char dword[] = { 0x01, 0x00, 0x00, 0x00 };
    char rec[8192];
    char path[NTI_PATH];
    NTI_VAL *vals;
    int n;
    int i;

    strcpy(rec, NTI_REC_HEAD "\r\n");
    for (i = 0; i < NTI_SET_MAX; i++) {
        char name[32];
        sprintf(name, "RdcUsbSet%02d", i);
        CHECK(inst_nt_set_key(name, path, sizeof(path)), "a setting's path");
        CHECK(inst_nt_rec_set_add(rec, sizeof(rec), path, NTI_REG_DWORD, 4,
                                  dword), "a distinct setting recorded");
    }
    CHECK_EQ(inst_nt_rec_set_count(rec), NTI_SET_MAX, "the record holds its "
             "full set");
    CHECK(inst_nt_set_key("RdcUsbLogVerbosity", path, sizeof(path)),
          "another setting's path");
    CHECK(!inst_nt_rec_set_add(rec, sizeof(rec), path, NTI_REG_DWORD, 4,
                               dword), "a 17th distinct setting refused");
    CHECK_EQ(inst_nt_rec_set_count(rec), NTI_SET_MAX, "still the full set");
    /* A recorded setting's value is replaced, not refused. */
    CHECK(inst_nt_set_key("RdcUsbSet00", path, sizeof(path)),
          "a recorded setting's path");
    CHECK(inst_nt_rec_set_add(rec, sizeof(rec), path, NTI_REG_DWORD, 4,
                              dword), "a recorded setting replaced");
    CHECK_EQ(inst_nt_rec_set_count(rec), NTI_SET_MAX, "the count unchanged");
    /* Every recorded entry is collected, not just the first 16. */
    vals = (NTI_VAL *)calloc((size_t)NTI_SET_MAX, sizeof(NTI_VAL));
    CHECK(vals != NULL, "the collected values' array");
    n = inst_nt_rec_set_collect(rec, vals, NTI_SET_MAX);
    CHECK_EQ(n, NTI_SET_MAX, "every recorded setting collected");
    free(vals);
}

/* A value recorded through the save: a failed save keeps the earlier entry
 * of a replacement and leaves a fresh one unrecorded. */
static void test_set_put(void)
{
    static const unsigned char dword[] = { 0x01, 0x00, 0x00, 0x00 };
    static const unsigned char dword2[] = { 0x02, 0x00, 0x00, 0x00 };
    char rec[8192];
    char before[8192];
    char path[NTI_PATH];
    char path2[NTI_PATH];
    int kind;
    unsigned long size;
    char sha[65];

    CHECK(inst_nt_set_key("RdcUsbLogVerbosity", path, sizeof(path)) &&
          inst_nt_set_key("RdcUsbInterruptMode", path2, sizeof(path2)),
          "two settings' paths");
    strcpy(rec, NTI_REC_HEAD "\r\n");
    CHECK_EQ(inst_nt_rec_set_put(rec, sizeof(rec), path, NTI_REG_DWORD, 4,
                                 dword, save_ok, NULL), 1,
             "a value set and saved");
    CHECK_EQ(inst_nt_rec_set_count(rec), 1, "one entry recorded");
    CHECK(inst_nt_rec_text_find(rec, path, &kind, &size, sha) &&
          kind == NTI_REC_SET && size == 4, "the entry is there");
    /* Replacing it with a save that fails: the earlier entry is restored. */
    strcpy(before, rec);
    CHECK_EQ(inst_nt_rec_set_put(rec, sizeof(rec), path, NTI_REG_DWORD, 4,
                                 dword2, save_fail, NULL), -1,
             "a failed save reports it");
    CHECK(strcmp(rec, before) == 0, "the earlier entry restored");
    /* A fresh value with a save that fails: the record is unchanged. */
    CHECK_EQ(inst_nt_rec_set_put(rec, sizeof(rec), path2, NTI_REG_DWORD, 4,
                                 dword2, save_fail, NULL), -1,
             "a failed save of a fresh value reports it");
    CHECK(strcmp(rec, before) == 0, "the record unchanged");
    CHECK_EQ(inst_nt_rec_set_count(rec), 1, "still one entry");
}

/* ---- /defaults' walk of the recorded /set values (task 19.4) -------------- */

/* A /defaults deletion that fails once for the named value, then succeeds. */
static int drop_fail_once(void *ctx, const char *name)
{
    int *failed = (int *)ctx;

    if (!*failed && strcmp(name, "RdcUsbLogVerbosity") == 0) {
        *failed = 1;
        return 0;
    }
    return 1;
}

static int drop_ok(void *ctx, const char *name)
{
    (void)ctx;
    (void)name;
    return 1;
}

static int drop_skip(void *ctx, const char *name)
{
    (void)ctx;
    if (strcmp(name, "RdcUsbLogVerbosity") == 0) {
        return -1;
    }
    return 1;
}

/* A value whose deletion fails keeps its set| entry and the run reports the
 * failure; a retry that succeeds drops it. A value the callback says
 * /defaults does not clear stays, without a failure. */
static void test_set_defaults(void)
{
    static const unsigned char dword[] = { 0x01, 0x00, 0x00, 0x00 };
    char rec[8192];
    char verb[NTI_PATH];
    char mode[NTI_PATH];
    int kind;
    unsigned long size;
    char sha[65];
    int failed = 0;

    CHECK(inst_nt_set_key("RdcUsbLogVerbosity", verb, sizeof(verb)) &&
          inst_nt_set_key("RdcUsbInterruptMode", mode, sizeof(mode)),
          "two settings' paths");
    strcpy(rec, NTI_REC_HEAD "\r\n");
    CHECK(inst_nt_rec_set_add(rec, sizeof(rec), verb, NTI_REG_DWORD, 4, dword) &&
          inst_nt_rec_set_add(rec, sizeof(rec), mode, NTI_REG_DWORD, 4, dword),
          "two recorded /set values");
    /* The first walk: one deletion fails, its entry stays, the other goes. */
    CHECK_EQ(inst_nt_rec_set_defaults(rec, drop_fail_once, &failed), 0,
             "a failed deletion reports the failure");
    CHECK(inst_nt_rec_text_find(rec, verb, &kind, &size, sha) &&
          kind == NTI_REC_SET, "the failed value's entry stays");
    CHECK(!inst_nt_rec_text_find(rec, mode, &kind, &size, sha),
          "the deleted value's entry goes");
    /* The retry: the deletion now succeeds, its entry goes. */
    CHECK_EQ(inst_nt_rec_set_defaults(rec, drop_ok, NULL), 1,
             "the retry deletes the rest");
    CHECK_EQ(inst_nt_rec_set_count(rec), 0, "the record is empty after it");
    /* A value the callback says /defaults does not clear stays, no failure. */
    strcpy(rec, NTI_REC_HEAD "\r\n");
    CHECK(inst_nt_rec_set_add(rec, sizeof(rec), verb, NTI_REG_DWORD, 4, dword),
          "a recorded /set value again");
    CHECK_EQ(inst_nt_rec_set_defaults(rec, drop_skip, NULL), 1,
             "a value not /defaults' is not a failure");
    CHECK_EQ(inst_nt_rec_set_count(rec), 1, "its entry stays");
}

static void test_host_start(void)
{
    static const char record[] =
        NTI_REC_HEAD "\r\nset|" NTI_HOST_START_PATH "|4|4|03000000\r\nend|1\r\n";
    char carried[NTI_REC_LINE] = NTI_REC_HEAD "\r\n";
    unsigned long prior = inst_nt_host_prior(record);

    CHECK_EQ(inst_nt_host_start(NTI_PRESENT, 4, 3, 0, 1), NTI_HOST_PROMOTE, "demand to system");
    CHECK_EQ(inst_nt_host_start(NTI_PRESENT, 4, 2, 0, 1), NTI_HOST_PROMOTE, "auto to system");
    CHECK_EQ(inst_nt_host_start(NTI_PRESENT, 4, 1, 0, 1), NTI_HOST_NONE, "system unchanged");
    CHECK_EQ(inst_nt_host_start(NTI_PRESENT, 4, 0, 0, 1), NTI_HOST_NONE, "boot unchanged");
    CHECK_EQ(inst_nt_host_start(NTI_PRESENT, 4, 4, 0, 1), NTI_HOST_REFUSE, "disabled refused");
    CHECK_EQ(inst_nt_host_start(NTI_ABSENT, 4, 0, 0, 1), NTI_HOST_REFUSE, "absent refused");
    CHECK_EQ(inst_nt_host_start(NTI_UNREAD, 4, 0, 0, 1), NTI_HOST_REFUSE, "unreadable refused");
    CHECK_EQ(inst_nt_host_start(NTI_PRESENT, 1, 0, 0, 1), NTI_HOST_REFUSE, "wrong type refused");
    CHECK_EQ(prior, 3, "read the original Start from the reserved row");
    CHECK_EQ(inst_nt_host_start(NTI_PRESENT, 4, 1, prior, 1), NTI_HOST_NONE, "repeat keeps original Start");
    CHECK_EQ(inst_nt_host_start(NTI_PRESENT, 4, 1, prior, 0), NTI_HOST_RESTORE, "restore system start we own");
    CHECK_EQ(inst_nt_host_start(NTI_PRESENT, 4, 2, prior, 0), NTI_HOST_NONE, "keep administrator's value");
    CHECK_EQ(inst_nt_host_start(NTI_ABSENT, 4, 0, prior, 0), NTI_HOST_NONE, "missing host needs no restore");
    CHECK_EQ(inst_nt_host_start(NTI_UNREAD, 4, 0, prior, 0), NTI_HOST_REFUSE, "unreadable host can be retried");
    CHECK_EQ(inst_nt_host_start(NTI_PRESENT, 4, 1, 0, 0), NTI_HOST_NONE, "system start we do not own");
    CHECK_EQ(inst_nt_rec_carry(carried, sizeof(carried), record, strlen(record), NULL, 0),
             1, "carry the Start row through upgrade");
    CHECK_EQ(inst_nt_host_prior(carried), prior, "upgrade retains original Start");
    CHECK_EQ(inst_nt_rec_set_count(carried), 0, "the reserved row uses no /set slot");
    inst_nt_rec_set_drop_all(carried);
    CHECK_EQ(inst_nt_host_prior(carried), prior, "clearing /set rows leaves host ownership");
    strcpy(carried, NTI_REC_HEAD "\r\n");
    CHECK_EQ(inst_nt_rec_carry(carried, sizeof(carried),
             NTI_REC_HEAD "\r\nend|0\r\n", sizeof(NTI_REC_HEAD "\r\nend|0\r\n") - 1,
             record, strlen(record)), 0, "an inactive folder cannot reintroduce a released prior value");
    CHECK_EQ(inst_nt_host_prior(carried), 0, "the registered folder owns the Start row");
}

/* Record 0097: where the kit's HOSTCTL.EXE is looked for and how one that
 * can connect sound is known. */
static void winmm_places(void)
{
    static const char image[] = "x\0HOSTCTL winmm auto   connect";
    static const char old[] = "HOSTCTL winmm remove\0HOSTCTL winmm aut";
    char out[NTI_PATH];
    char small[12];

    CHECK(inst_nt_winmm_place(0, "D:\\KIT", "C:\\WINNT", out, sizeof(out)) &&
          !strcmp(out, "D:\\KIT\\HOST\\HOSTCTL.EXE"), "the kit's HOST folder first");
    CHECK(inst_nt_winmm_place(1, "D:\\KIT\\", "C:\\WINNT", out, sizeof(out)) &&
          !strcmp(out, "D:\\KIT\\HOSTCTL.EXE"), "then the kit's folder");
    CHECK(inst_nt_winmm_place(2, "", "C:\\WINNT", out, sizeof(out)) &&
          !strcmp(out, "C:\\WINNT\\WINWDM\\HOST\\HOSTCTL.EXE"), "WINWDM\\HOST");
    CHECK(inst_nt_winmm_place(3, "", "C:\\WINNT", out, sizeof(out)) &&
          !strcmp(out, "C:\\WINNT\\WINWDM\\HOSTCTL.EXE"), "WINWDM");
    CHECK(!inst_nt_winmm_place(0, "", "C:\\WINNT", out, sizeof(out)),
          "no InstallLocation, no place");
    CHECK(!inst_nt_winmm_place(NTI_WINMM_PLACES, "D:\\KIT", "C:\\WINNT", out,
                               sizeof(out)), "no fifth place");
    CHECK(!inst_nt_winmm_place(3, "", "C:\\WINNT", small, sizeof(small)),
          "a place that does not fit is refused");
    CHECK(inst_nt_winmm_image((const unsigned char *)image, sizeof(image) - 1),
          "the help line is found");
    CHECK(!inst_nt_winmm_image((const unsigned char *)old, sizeof(old) - 1),
          "an earlier HOSTCTL has no winmm auto");
    CHECK(!inst_nt_winmm_image((const unsigned char *)image, 3),
          "a file shorter than the line");
    CHECK(inst_nt_winmm_dll("C:\\K\\HOSTCTL.EXE", out, sizeof(out)) &&
          !strcmp(out, "C:\\K\\WDMWAVE.DLL"), "WDMWAVE.DLL beside it");
    CHECK(!inst_nt_winmm_dll("HOSTCTL.EXE", out, sizeof(out)), "a path is needed");
    CHECK(!inst_nt_winmm_dll("C:\\K\\HOSTCTL.EXE", small, sizeof(small)),
          "a name that does not fit is refused");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    winmm_places();
    test_cmp();
    test_inf_lines();
    test_fixture();
    test_ids_keys();
    test_real();
    test_class();
    test_audio();
    test_cm_add();
    test_add_errors();
    test_boxes();
    test_gb();
    test_reads();
    test_host_start();
    test_usbd();
    test_record();
    test_whole();
    test_carry();
    test_root();
    test_boot_systems();
    test_boot();
    test_set_gate();
    test_set_rec();
    test_fast_poll();
    test_set_apply();
    test_set_limit();
    test_set_put();
    test_set_defaults();
    printf("test_ntinst: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
