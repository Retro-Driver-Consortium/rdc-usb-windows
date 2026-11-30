/*
 * test_ntkeys.c - the host test of rdcukeys.c, the key list's generator of
 * rdcuboot.sys (design record 0068, sections 3.1, item 2, and 7; questions
 * 1761 and 1695): the list made from an INF by the installer's own reader
 * (src/installer/rdcu_inst_nt.c) is read back with the piece's own parser
 * (src/ntboot/rdcubtp.c, RdcubKeysNext and RdcubKeyBytes) and held, value
 * by value and key by key, to the writes of the installer's NT route
 * (src/installer/rdcu_inst_ntw.c, write_driver and write_id), restated
 * here over the same plan; the host's wait values and their
 * [Config.wdmhost] lines; and each form the list cannot hold refused.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../installer/rdcu_inst_nt.h"
#include "../ntboot/rdcukeys.h"
#include "../bootconv/rdcubio.h"
#define RDCUB_READ RDCUB_IMAGE_READ
#include "../ntboot/rdcubtp.h"
#undef RDCUB_READ
#include "test_harness.h"

/* test_ntinst.c's fixture: every kind of value the reader takes. */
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
    "HKR,,Bin,1,01,fe\r\n"
    "HKR,,Text,0x00000002,\"auto\"\r\n"
    "HKR,,Expand,0x00020000,\"%%SystemRoot%%\"\r\n"
    "HKR,,Multi,0x00010000,a,b\r\n"
    "HKR,,,,\"default\"\r\n"
    "HKR,,Empty,,\r\n"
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

#define MAXE 400

/* A write: its key (relative to Services), value name, registry type and
 * bytes; or a key made with no value (Type 0). */
typedef struct ENTRY {
    char Key[400];
    char Name[NTI_NAME];
    unsigned long Type;
    unsigned long Size;
    unsigned char Data[4096];          /* the fixture's longest value is its HardwareIds */
} ENTRY;

static ENTRY want[MAXE], got[MAXE];
static int nWant, nGot;
static NTI_DRV drv;

static const char *rel(const char *full)
{
    size_t n = strlen(NTI_SVC_ROOT);
    return strncmp(full, NTI_SVC_ROOT, n) == 0 ? full + n + 1 : full;
}

static void add(ENTRY *t, int *n, const char *key, const char *name, unsigned long type, const void *data,
                unsigned long size)
{
    ENTRY *e;
    if (*n >= MAXE || size > sizeof(e->Data)) {
        CHECK(0, "the test's table holds the entry");
        return;
    }
    e = &t[(*n)++];
    strcpy(e->Key, key);
    strcpy(e->Name, name);
    e->Type = type;
    e->Size = size;
    if (size) memcpy(e->Data, data, size);
}

/* write_driver and write_id (rdcu_inst_ntw.c) over the plan, as the
 * registry would hold them: each key their key_make makes, each value
 * their RegSetValueExA writes, in their order. */
static void engine(const NTI_DRV *d)
{
    char path[512], image[NTI_KEY], sub[600];
    static char ids[NTI_IDS * NTI_ID + 2];
    size_t idSize = inst_nt_hwids(d, ids, sizeof(ids));
    int i, j;
    nWant = 0;
    inst_nt_drv_key(d->Name, path, sizeof(path));
    inst_nt_image_path(d->Image, image, sizeof(image));
    add(want, &nWant, rel(path), "", 0, NULL, 0);
    add(want, &nWant, rel(path), "ImagePath", NTI_REG_SZ, image, (unsigned long)strlen(image) + 1);
    add(want, &nWant, rel(path), "HardwareIds", NTI_REG_MULTI_SZ, ids, (unsigned long)idSize);
    for (i = 0; i < d->IdCount; i++) {
        const NTI_SECT *s;
        unsigned char f[4];
        if (!d->Ids[i].Kept || d->Ids[i].Sect < 0) continue;
        s = &d->Sects[d->Ids[i].Sect];
        inst_nt_addreg_key(d->Name, d->Ids[i].Id, path, sizeof(path));
        add(want, &nWant, rel(path), "", 0, NULL, 0);
        for (j = s->First; j < s->First + s->Count; j++) {
            const NTI_VAL *v = &d->Vals[j];
            sprintf(sub, "%s\\%s", rel(path), v->Key);
            add(want, &nWant, sub, "", 0, NULL, 0);
            if (v->KeyOnly || v->Delete) continue;   /* a deletion in a key just made: nothing */
            add(want, &nWant, sub, v->Name, v->Type, v->Data, v->Size);
        }
        if (s->Function >= 0) {
            f[0] = (unsigned char)s->Function;
            f[1] = f[2] = f[3] = 0;
            add(want, &nWant, rel(path), "Function", NTI_REG_DWORD, f, 4);
        }
        if (d->Class[0]) add(want, &nWant, rel(path), "Class", NTI_REG_SZ, d->Class, (unsigned long)strlen(d->Class) + 1);
        if (d->ClassGuid[0])
            add(want, &nWant, rel(path), "ClassGuid", NTI_REG_SZ, d->ClassGuid, (unsigned long)strlen(d->ClassGuid) + 1);
    }
}

/* The list read back with the piece's parser, as the piece writes it. */
static int readBack(const char *text, unsigned long len)
{
    RDCUB_KEYLINE l;
    unsigned long pos = 0;
    char key[400], name[NTI_NAME];
    unsigned char data[sizeof(got[0].Data)];
    int r;
    nGot = 0;
    key[0] = 0;
    while ((r = RdcubKeysNext(text, len, &pos, &l)) == 1) {
        unsigned long n = 0, i;
        if (l.Kind == RDCUB_KEY_KEY) {
            memcpy(key, l.Text, l.TextLength);
            key[l.TextLength] = 0;
            add(got, &nGot, key, "", 0, NULL, 0);
            continue;
        }
        memcpy(name, l.Name, l.NameLength);
        name[l.NameLength] = 0;
        switch (l.Kind) {
        case RDCUB_KEY_DWORD:
            for (i = 0; i < 4; i++) data[i] = (unsigned char)(l.Dword >> (8 * i));
            add(got, &nGot, key, name, NTI_REG_DWORD, data, 4);
            break;
        case RDCUB_KEY_BINARY:
            add(got, &nGot, key, name, NTI_REG_BINARY, data, (unsigned long)RdcubKeyBytes(&l, data, sizeof(data)));
            break;
        default:
            for (i = 0; i < l.TextLength; i++) data[n++] = (unsigned char)(l.Kind == RDCUB_KEY_MULTI && l.Text[i] == '|' ? 0 : l.Text[i]);
            data[n++] = 0;
            if (l.Kind == RDCUB_KEY_MULTI) data[n++] = 0;
            add(got, &nGot, key, name,
                l.Kind == RDCUB_KEY_SZ ? NTI_REG_SZ : l.Kind == RDCUB_KEY_EXPAND ? NTI_REG_EXPAND_SZ : NTI_REG_MULTI_SZ,
                data, n);
        }
    }
    return r;
}

/* Whether a key is made by the list (a key line), or a value is written
 * with the same type and bytes. */
static int found(const ENTRY *w)
{
    int i;
    for (i = 0; i < nGot; i++) {
        const ENTRY *g = &got[i];
        if (strcmp(g->Key, w->Key) != 0 || strcmp(g->Name, w->Name) != 0 || g->Type != w->Type) continue;
        if (w->Type == 0) return 1;
        if (g->Size == w->Size && memcmp(g->Data, w->Data, w->Size) == 0) return 1;
    }
    return 0;
}

static int count(const ENTRY *t, int n, int values)
{
    int i, c = 0;
    for (i = 0; i < n; i++) c += values ? t[i].Type != 0 : t[i].Type == 0;
    return c;
}

/* Whether two key lines in a row name the same key. */
static int twice(const char *t)
{
    const char *prev = NULL, *p = t;
    size_t prevLen = 0;
    while (*p) {
        const char *e = strstr(p, "\r\n");
        size_t n = e ? (size_t)(e - p) : strlen(p);
        if (p[0] == 'K') {
            if (prev != NULL && n == prevLen && strncmp(p, prev, n) == 0) return 1;
            prev = p;
            prevLen = n;
        } else {
            prev = NULL;
        }
        p += n;
        if (e) p += 2;
    }
    return 0;
}

static char keysBuf[200000], cfgBuf[200000];

static void fresh(RDCUK_OUT *o, char *buf, size_t cap)
{
    o->Text = buf;
    o->Len = 0;
    o->Cap = cap;
    o->Over = 0;
    o->Last[0] = 0;
    buf[0] = 0;
}

static void listed(void)
{
    NTI_INF inf;
    RDCUK_OUT keys, cfg;
    char why[400];
    int i, all = 1;
    static RDCUB_ROW converterRows[RDCUB_MAX_ROWS];
    RDCUB_VIEW generated;
    unsigned converterCount;

    CHECK(inst_nt_inf_load(&inf, fixture, sizeof(fixture) - 1), "the fixture loaded");
    CHECK(inst_nt_drv_read(&inf, "rdcutest", "rdcutest.sys", NTI_T_EHCI, &drv), "the installer's reader takes it");
    fresh(&keys, keysBuf, sizeof(keysBuf));
    fresh(&cfg, cfgBuf, sizeof(cfgBuf));
    CHECK(rdcuk_driver(&keys, NULL, &drv, why, sizeof(why)), "the generator takes the plan");
    CHECK(strstr(keys.Text, "B Bin 01fe\r\n") != NULL, "a REG_BINARY value in the list's form");
    CHECK(strstr(keys.Text, "M Multi a|b\r\n") != NULL, "a REG_MULTI_SZ value in the list's form");
    CHECK(strstr(keys.Text, "S @ default\r\n") != NULL && strstr(keys.Text, "S Empty\r\n") != NULL,
          "the default value and an empty string");
    CHECK(strstr(keys.Text, "Gone") == NULL && strstr(keys.Text, "Win95Only") == NULL && strstr(keys.Text, "Never") == NULL,
          "no deletion, no value of the Windows 95 section, no HKLM line");
    CHECK(!twice(keys.Text), "no key named twice in a row");
    CHECK(readBack(keys.Text, (unsigned long)keys.Len) == 0, "the piece's parser reads the whole list");
    engine(&drv);
    for (i = 0; i < nWant; i++) {
        if (!found(&want[i])) {
            printf("  not in the list: %s %s type %lu\n", want[i].Key, want[i].Name, want[i].Type);
            all = 0;
        }
    }
    CHECK(all, "every key and value the installer's route writes is in the list, with its type and bytes");
    CHECK(count(got, nGot, 1) == count(want, nWant, 1), "and the list writes no value the route does not");
    /* 2 of the driver; 14 each for the two ids of Ctl.Dev (its 11 entries,
       Function, Class, ClassGuid); 3 for Root.Dev's id (Function 0, Class,
       ClassGuid); 2 for Other.Dev's, whose service is another's (no
       Function); none for the raw scan's id */
    CHECK_EQ(count(want, nWant, 1), 35, "the fixture's values");
    inst_nt_inf_free(&inf);

    CHECK(rdcuk_waits(&keys, &cfg, why, sizeof(why)), "append waits to the generated inventory");
    generated.Data = (const unsigned char *)keys.Text;
    generated.Size = keys.Len;
    CHECK(RdcubHostedRows(generated, converterRows, RDCUB_MAX_ROWS, &converterCount),
          "the converter reads the generator's driver rows and two waits");
    CHECK_EQ(converterCount, 35, "the converter keeps the driver rows and uses the waits as proof");
    fresh(&cfg, cfgBuf, sizeof(cfgBuf));
    fresh(&keys, keysBuf, sizeof(keysBuf));
    CHECK(rdcuk_waits(&keys, &cfg, why, sizeof(why)), "the wait values");
    CHECK(strcmp(keys.Text, "K WDMHOST\r\nD BootQuietMs fa0\r\nD BootWaitMs 2710\r\n") == 0, "in the list: 4000 and 10000 ms");
    CHECK(strcmp(cfg.Text, "value = \"\", BootQuietMs, REG_DWORD, fa0\r\nvalue = \"\", BootWaitMs, REG_DWORD, 2710\r\n") == 0,
          "in [Config.wdmhost], relative to the host's own key");
}

static void refused(void)
{
    static NTI_DRV d;
    RDCUK_OUT keys;
    char why[400];
    int i, v = -1;

    for (i = 0; i < drv.ValCount; i++) if (strcmp(drv.Vals[i].Name, "Text") == 0) v = i;
    CHECK(v >= 0, "the fixture's Text value found");
    if (v < 0) return;
    d = drv;
    strcpy(d.Vals[v].Name, "Two words");
    fresh(&keys, keysBuf, sizeof(keysBuf));
    CHECK(!rdcuk_driver(&keys, NULL, &d, why, sizeof(why)) && strstr(why, "Two words") != NULL, "a name with a blank refused, named");
    d = drv;
    memcpy(d.Vals[v].Data, "a\"b", 4);
    d.Vals[v].Size = 4;
    fresh(&keys, keysBuf, sizeof(keysBuf));
    CHECK(!rdcuk_driver(&keys, NULL, &d, why, sizeof(why)), "a string with a quote refused");
    d = drv;
    d.Vals[v].Type = NTI_REG_MULTI_SZ;
    memcpy(d.Vals[v].Data, "a|b\0\0", 5);
    d.Vals[v].Size = 5;
    fresh(&keys, keysBuf, sizeof(keysBuf));
    CHECK(!rdcuk_driver(&keys, NULL, &d, why, sizeof(why)), "a multi string with a '|' refused");
    d = drv;
    d.Vals[v].Type = NTI_REG_BINARY;
    d.Vals[v].Size = 0;
    fresh(&keys, keysBuf, sizeof(keysBuf));
    CHECK(!rdcuk_driver(&keys, NULL, &d, why, sizeof(why)), "a binary value of no byte refused");
    d = drv;
    d.Vals[v].Type = 11;
    fresh(&keys, keysBuf, sizeof(keysBuf));
    CHECK(!rdcuk_driver(&keys, NULL, &d, why, sizeof(why)), "a type the list has no form for refused");
    d = drv;
    d.Vals[v].Data[d.Vals[v].Size - 1] = 'x';
    fresh(&keys, keysBuf, sizeof(keysBuf));
    CHECK(!rdcuk_driver(&keys, NULL, &d, why, sizeof(why)), "a string with no terminator refused");
    /* An id the boxes leave out: no AddReg key, not in HardwareIds. */
    d = drv;
    for (i = 0; i < d.IdCount; i++) if (strcmp(d.Ids[i].Id, "PCI\\CC_0C0300") == 0) d.Ids[i].Kept = 0;
    fresh(&keys, keysBuf, sizeof(keysBuf));
    CHECK(rdcuk_driver(&keys, NULL, &d, why, sizeof(why)) && strstr(keys.Text, "CC_0C0300") == NULL &&
              strstr(keys.Text, "PCI#CC_0C0320") != NULL,
          "an id the boxes leave out has no key and no place in HardwareIds");
    fresh(&keys, keysBuf, 64);
    CHECK(!rdcuk_driver(&keys, NULL, &drv, why, sizeof(why)) && keys.Over, "an output too small refused");
    CHECK(rdcuk_kind("xhci") == NTI_T_XHCI && rdcuk_kind("ehci") == NTI_T_EHCI && rdcuk_kind("host") == NTI_T_HOST &&
              rdcuk_kind("child") == NTI_T_CHILD && rdcuk_kind("uhci") == NTI_T_UHCI && rdcuk_kind("ohci") == NTI_T_OHCI && rdcuk_kind("bad") == -1,
          "the kinds");
}

static void companionKinds(void)
{
    NTI_INF inf;
    static NTI_DRV d;
    char companionFixture[sizeof(fixture)];
    char *code;
    RDCUK_OUT keys;
    char why[400];
    int kind, i, raw;

    strcpy(companionFixture, fixture);
    code = strstr(companionFixture, "pci\\cc_0c0300");
    CHECK(code != NULL, "companion class code found");
    if (code == NULL) return;
    code[11] = '1';
    CHECK(inst_nt_inf_load(&inf, companionFixture, sizeof(companionFixture) - 1), "companion fixture loaded");
    for (kind = NTI_T_UHCI; kind <= NTI_T_OHCI; kind++) {
        CHECK(inst_nt_drv_read(&inf, "rdcutest", "rdcutest.sys", kind, &d), "companion kind reads INF");
        raw = 0;
        for (i = 0; i < d.IdCount; i++) {
            if (strcmp(d.Ids[i].Id, "PCI\\VEN_1234&DEV_5678") == 0) raw = d.Ids[i].Type == kind && d.Ids[i].Kept;
            if (strcmp(d.Ids[i].Id, "PCI\\CC_0C0310") == 0)
                CHECK(d.Ids[i].Type == NTI_T_OHCI && d.Ids[i].Kept, "OHCI class code keeps its type");
            if (strcmp(d.Ids[i].Id, "PCI\\CC_0C0320") == 0)
                CHECK(d.Ids[i].Type == NTI_T_EHCI && d.Ids[i].Kept, "EHCI class code keeps its type");
        }
        CHECK(raw, "non-class PCI id uses the selected companion kind");
        fresh(&keys, keysBuf, sizeof(keysBuf));
        CHECK(rdcuk_driver(&keys, NULL, &d, why, sizeof(why)) &&
              strstr(keys.Text, "PCI\\VEN_1234&DEV_5678") != NULL, "non-class id is listed for each companion kind");
    }
    inst_nt_inf_free(&inf);
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    listed();
    refused();
    companionKinds();
    printf("test_ntkeys: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
