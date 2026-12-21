/*
 * rdcukeys.c - the key list of rdcuboot.sys and the [Config.wdmhost]
 * section of the NT 3.1 to 4.0 driver disk's txtsetup.oem, made at build
 * time from the package's nt3-4\ INFs by the installer's own INF reader
 * (design record 0068, section 3.1, item 2, and section 3.2): a program of
 * the build host, built by scripts\build-ntboot.ps1 with
 * src\installer\rdcu_inst_nt.c.
 *
 *   rdcukeys <key list out> <config out> <name> <image> <inf> <kind> ...
 *
 * one quadruple per hosted driver, <kind> uhci, ohci, xhci, ehci, host or child (the
 * pciType of inst_nt_drv_read). Every id is kept, as with every controller
 * type ticked. The writes are those of the installer's NT route
 * (src\installer\rdcu_inst_ntw.c, write_driver and write_id), in their
 * order: under Services\WDMHOST\Drivers\<NAME> ImagePath and HardwareIds;
 * under each kept id's AddReg\<ID> (an id of the raw scan alone gets none)
 * the install section's entries, then Function, Class and ClassGuid. Then
 * the host's wait values, BootQuietMs and BootWaitMs (record 0068, section
 * 3.4; roadmap question 1930). What the list cannot say, it refuses, naming it: a
 * REG_BINARY value of no byte, a name with a blank, a '|' in a
 * REG_MULTI_SZ string, a '"' in any string. An entry that deletes a value is left out: the
 * piece writes only what is missing, into keys the installer has not
 * made, and Setup's [Config] writes no deletion.
 *
 * The list's form is rdcubtp.h's (RdcubKeysNext reads it); txtsetup.oem's
 * value lines are the NT 4.0 DDK's ddk\src\setup\TXTSETUP.OEM form, the key
 * relative to Services\wdmhost, a REG_DWORD in hexadecimal as
 * src\nt\TXTSETUP.OEM writes one, a REG_BINARY as its bytes in hexadecimal
 * (inferred from that file's REG_DWORD form, not read in Setup). A key with no value of its own is a key
 * line of the list and nothing in [Config], which makes keys only with a
 * value.
 *
 * Exit 0 written; 1 otherwise, the reason on stderr.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rdcu_inst_nt.h"
#include "rdcukeys.h"

/* An output of NULL takes everything and keeps nothing. */
static int put(RDCUK_OUT *o, const char *s)
{
    size_t n = strlen(s);
    if (o == NULL) return 1;
    if (o->Len + n + 1 > o->Cap) {
        o->Over = 1;
        return 0;
    }
    memcpy(o->Text + o->Len, s, n + 1);
    o->Len += n;
    return 1;
}

static int bad(char *why, size_t cap, const char *a, const char *b)
{
    if (why != NULL && cap > 0) {
        size_t n = strlen(a) + strlen(b) + 1;
        if (n <= cap) {
            strcpy(why, a);
            strcat(why, b);
        } else {
            why[0] = '\0';
        }
    }
    return 0;
}

/* A value name (or "" for the default value) checked for the list's form. */
static int name_ok(const char *n)
{
    for (; *n != '\0'; n++) {
        if (*n == ' ' || *n == '\t' || *n == '"' || *n == ',' || (unsigned char)*n < 0x20) {
            return 0;
        }
    }
    return 1;
}

/* A string checked: no quote, no control byte, and no '|' in a multi. */
static int text_ok(const char *t, size_t n, int multi)
{
    size_t i;
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)t[i];
        if (c == '"' || c < 0x20 || c >= 0x80 || (multi && c == '|')) {
            return 0;
        }
    }
    return 1;
}

/* A REG_MULTI_SZ's data checked: closed by a NUL, every other byte one a
 * string may hold, as text_ok's with '|' refused. */
static int multi_ok(const unsigned char *d, unsigned long size)
{
    unsigned long i;
    if (size == 0 || d[size - 1] != 0) return 0;
    for (i = 0; i < size; i++) {
        unsigned char c = d[i];
        if (c != 0 && (c == '"' || c == '|' || c < 0x20 || c >= 0x80)) return 0;
    }
    return 1;
}

/* The key's path relative to Services, from the installer's
 * SYSTEM\CurrentControlSet\Services\... */
static const char *rel(const char *full)
{
    size_t n = strlen(NTI_SVC_ROOT);
    return strncmp(full, NTI_SVC_ROOT, n) == 0 && full[n] == '\\' ? full + n + 1 : full;
}

/* One key line in both outputs' terms: the list's "K <path>", and the
 * config's key relative to WDMHOST ("" for WDMHOST itself) kept for the
 * value lines that follow. */
static int key_line(RDCUK_OUT *keys, const char *path, char *cfgKey, size_t cap)
{
    const char *r = rel(path);
    const char *host = "WDMHOST";
    size_t h = strlen(host);
    if (strncmp(r, host, h) != 0 || (r[h] != '\0' && r[h] != '\\') || strlen(r) >= cap ||
        strchr(r, ' ') != NULL || strchr(r, ',') != NULL || strchr(r, '"') != NULL) {
        return 0;
    }
    strcpy(cfgKey, r[h] == '\\' ? r + h + 1 : "");
    if (strlen(r) < sizeof(keys->Last) && strcmp(keys->Last, r) == 0) return 1;
    if (strlen(r) < sizeof(keys->Last)) strcpy(keys->Last, r);
    else keys->Last[0] = '\0';
    return put(keys, "K ") && put(keys, r) && put(keys, "\r\n");
}

static int cfg_head(RDCUK_OUT *cfg, const char *cfgKey, const char *name, const char *type)
{
    return put(cfg, "value = ") && put(cfg, cfgKey[0] != '\0' ? cfgKey : "\"\"") && put(cfg, ", ") &&
           put(cfg, name[0] != '\0' ? name : "\"\"") && put(cfg, ", ") && put(cfg, type) && put(cfg, ", ");
}

static int value_dword(RDCUK_OUT *keys, RDCUK_OUT *cfg, const char *cfgKey, const char *name, unsigned long v)
{
    char hex[16];
    sprintf(hex, "%lx", v & 0xFFFFFFFFUL);
    return put(keys, "D ") && put(keys, name[0] != '\0' ? name : "@") && put(keys, " ") && put(keys, hex) &&
           put(keys, "\r\n") && cfg_head(cfg, cfgKey, name, "REG_DWORD") && put(cfg, hex) && put(cfg, "\r\n");
}

/* A REG_SZ or REG_EXPAND_SZ value, its text without its terminator. */
static int value_sz(RDCUK_OUT *keys, RDCUK_OUT *cfg, const char *cfgKey, const char *name, int expand,
                    const char *text)
{
    if (!put(keys, expand ? "X " : "S ") || !put(keys, name[0] != '\0' ? name : "@")) return 0;
    if (text[0] != '\0' && (!put(keys, " ") || !put(keys, text))) return 0;
    return put(keys, "\r\n") && cfg_head(cfg, cfgKey, name, expand ? "REG_EXPAND_SZ" : "REG_SZ") &&
           put(cfg, "\"") && put(cfg, text) && put(cfg, "\"\r\n");
}

/* A REG_MULTI_SZ value from its data, strings each with its NUL and the
 * list's closing NUL. */
static int value_multi(RDCUK_OUT *keys, RDCUK_OUT *cfg, const char *cfgKey, const char *name,
                       const unsigned char *data, unsigned long size)
{
    unsigned long i = 0;
    int first = 1;
    if (!put(keys, "M ") || !put(keys, name[0] != '\0' ? name : "@") ||
        !cfg_head(cfg, cfgKey, name, "REG_MULTI_SZ")) {
        return 0;
    }
    while (i < size && data[i] != 0) {
        const char *s = (const char *)data + i;
        size_t n = strlen(s);
        if (!put(keys, first ? " " : "|") || !put(keys, s) || !put(cfg, first ? "\"" : ", \"") || !put(cfg, s) ||
            !put(cfg, "\"")) {
            return 0;
        }
        first = 0;
        i += (unsigned long)n + 1;
    }
    if (first && !put(cfg, "\"\"")) return 0;
    return put(keys, "\r\n") && put(cfg, "\r\n");
}

/* A REG_BINARY value, two hexadecimal digits a byte; one of no byte is
 * refused (the list has no form for it). */
static int value_binary(RDCUK_OUT *keys, RDCUK_OUT *cfg, const char *cfgKey, const char *name,
                        const unsigned char *data, unsigned long size)
{
    char hex[3];
    unsigned long i;
    if (size == 0 || !put(keys, "B ") || !put(keys, name[0] != '\0' ? name : "@") || !put(keys, " ") ||
        !cfg_head(cfg, cfgKey, name, "REG_BINARY")) {
        return 0;
    }
    for (i = 0; i < size; i++) {
        sprintf(hex, "%02x", (unsigned)data[i]);
        if (!put(keys, hex) || !put(cfg, hex)) return 0;
    }
    return put(keys, "\r\n") && put(cfg, "\r\n");
}

/* A value of an install section, as write_id writes it. */
static int one_val(RDCUK_OUT *keys, RDCUK_OUT *cfg, const char *idKey, const NTI_VAL *v, char *why, size_t cap)
{
    char path[NTI_KEY * 2 + NTI_ID + 64];
    char cfgKey[sizeof(path)];
    char text[NTI_DATA + 1];

    if (strlen(idKey) + 1 + strlen(v->Key) >= sizeof(path)) return bad(why, cap, "a key too long: ", v->Key);
    strcpy(path, idKey);
    strcat(path, "\\");
    strcat(path, v->Key);
    if (!key_line(keys, path, cfgKey, sizeof(cfgKey))) return bad(why, cap, "a key the list cannot hold: ", path);
    if (v->KeyOnly || v->Delete) return 1;
    if (!name_ok(v->Name)) return bad(why, cap, "a value name the list cannot hold: ", v->Name);
    switch (v->Type) {
    case NTI_REG_DWORD:
        return value_dword(keys, cfg, cfgKey, v->Name,
                           (unsigned long)v->Data[0] | (unsigned long)v->Data[1] << 8 |
                               (unsigned long)v->Data[2] << 16 | (unsigned long)v->Data[3] << 24) ||
               bad(why, cap, "the output is too long", "");
    case NTI_REG_SZ:
    case NTI_REG_EXPAND_SZ:
        if (v->Size == 0 || v->Data[v->Size - 1] != 0 || !text_ok((const char *)v->Data, v->Size - 1, 0)) {
            return bad(why, cap, "a string the list cannot hold, value ", v->Name);
        }
        memcpy(text, v->Data, v->Size);
        return value_sz(keys, cfg, cfgKey, v->Name, v->Type == NTI_REG_EXPAND_SZ, text) ||
               bad(why, cap, "the output is too long", "");
    case NTI_REG_MULTI_SZ:
        if (!multi_ok(v->Data, v->Size)) return bad(why, cap, "a string the list cannot hold, value ", v->Name);
        return value_multi(keys, cfg, cfgKey, v->Name, v->Data, v->Size) ||
               bad(why, cap, "the output is too long", "");
    case NTI_REG_BINARY:
        return value_binary(keys, cfg, cfgKey, v->Name, v->Data, v->Size) ||
               bad(why, cap, "a binary value the list cannot hold, or the output too long, value ", v->Name);
    default:
        return bad(why, cap, "a value of a type the list cannot hold, value ", v->Name);
    }
}

int rdcuk_driver(RDCUK_OUT *keys, RDCUK_OUT *cfg, const NTI_DRV *d, char *why, size_t cap)
{
    char path[NTI_KEY * 2 + NTI_ID + 64];
    char cfgKey[sizeof(path)];
    char image[NTI_KEY];
    char *ids;
    size_t idSize;
    int i, j, ok = 1;

    ids = (char *)malloc(NTI_IDS * NTI_ID + 2);
    if (ids == NULL) return bad(why, cap, "out of memory", "");
    idSize = inst_nt_hwids(d, ids, NTI_IDS * NTI_ID + 2);
    if (idSize == 0 || !inst_nt_drv_key(d->Name, path, sizeof(path)) ||
        !inst_nt_image_path(d->Image, image, sizeof(image))) {
        free(ids);
        return bad(why, cap, "a key or value too long for ", d->Name);
    }
    if (!multi_ok((const unsigned char *)ids, (unsigned long)idSize) || !text_ok(image, strlen(image), 0)) {
        free(ids);
        return bad(why, cap, "a hardware id or image name the list cannot hold, driver ", d->Name);
    }
    if (!key_line(keys, path, cfgKey, sizeof(cfgKey)) || !value_sz(keys, cfg, cfgKey, "ImagePath", 0, image) ||
        !value_multi(keys, cfg, cfgKey, "HardwareIds", (const unsigned char *)ids, (unsigned long)idSize) ||
        (d->HidPollMs != 0 && !value_dword(keys, cfg, cfgKey, "RdcUsbHidPollMs",
                                           d->HidPollMs))) {
        free(ids);
        return bad(why, cap, "the output is too long at ", d->Name);
    }
    free(ids);
    for (i = 0; ok && i < d->IdCount; i++) {
        const NTI_HWID *id = &d->Ids[i];
        const NTI_SECT *s;
        if (!id->Kept || id->Sect < 0) continue;
        s = &d->Sects[id->Sect];
        if (!inst_nt_addreg_key(d->Name, id->Id, path, sizeof(path))) return bad(why, cap, "a key too long: ", id->Id);
        if (!key_line(keys, path, cfgKey, sizeof(cfgKey))) return bad(why, cap, "a key the list cannot hold: ", path);
        for (j = s->First; ok && j < s->First + s->Count; j++) ok = one_val(keys, cfg, path, &d->Vals[j], why, cap);
        if (!ok) return 0;
        /* back to the id's own key for its last three values */
        if (!key_line(keys, path, cfgKey, sizeof(cfgKey))) return bad(why, cap, "a key the list cannot hold: ", path);
        if (s->Function >= 0 && !value_dword(keys, cfg, cfgKey, "Function", (unsigned long)s->Function)) ok = 0;
        if (ok && d->Class[0] != '\0' &&
            (!text_ok(d->Class, strlen(d->Class), 0) || !value_sz(keys, cfg, cfgKey, "Class", 0, d->Class))) ok = 0;
        if (ok && d->ClassGuid[0] != '\0' &&
            (!text_ok(d->ClassGuid, strlen(d->ClassGuid), 0) ||
             !value_sz(keys, cfg, cfgKey, "ClassGuid", 0, d->ClassGuid))) ok = 0;
        if (!ok) return bad(why, cap, "a value the list cannot hold, or the output too long, at ", path);
    }
    return 1;
}

int rdcuk_waits(RDCUK_OUT *keys, RDCUK_OUT *cfg, char *why, size_t cap)
{
    char cfgKey[16];
    if (!key_line(keys, NTI_HOST_KEY, cfgKey, sizeof(cfgKey)) ||
        !value_dword(keys, cfg, cfgKey, "BootQuietMs", RDCUK_QUIET_MS) ||
        !value_dword(keys, cfg, cfgKey, "BootWaitMs", RDCUK_WAIT_MS)) {
        return bad(why, cap, "the output is too long at the wait values", "");
    }
    return 1;
}

int rdcuk_kind(const char *k)
{
    if (strcmp(k, "uhci") == 0) return NTI_T_UHCI;
    if (strcmp(k, "ohci") == 0) return NTI_T_OHCI;
    if (strcmp(k, "xhci") == 0) return NTI_T_XHCI;
    if (strcmp(k, "ehci") == 0) return NTI_T_EHCI;
    if (strcmp(k, "host") == 0) return NTI_T_HOST;
    if (strcmp(k, "child") == 0) return NTI_T_CHILD;
    return -1;
}

/* The host suite (tests/host/test_ntkeys.c) links the functions above and
 * has a main of its own. */
#if !defined(RDCUKEYS_NO_MAIN) && !defined(XHCI_HOST_TEST)
static char *slurp(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    char *b;
    long n;
    if (f == NULL) return NULL;
    if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    b = (char *)malloc((size_t)n + 1);
    if (b != NULL && fread(b, 1, (size_t)n, f) != (size_t)n) {
        free(b);
        b = NULL;
    }
    fclose(f);
    if (b != NULL) {
        b[n] = 0;
        *len = (size_t)n;
    }
    return b;
}

static int spill(const char *path, const RDCUK_OUT *o)
{
    FILE *f = fopen(path, "wb");
    int ok;
    if (f == NULL) return 0;
    ok = fwrite(o->Text, 1, o->Len, f) == o->Len;
    return fclose(f) == 0 && ok;
}

int main(int argc, char **argv)
{
    static NTI_DRV d;
    RDCUK_OUT keys, cfg;
    char why[400];
    int i;

    if (argc < 7 || (argc - 3) % 4 != 0) {
        fprintf(stderr, "usage: rdcukeys <key list out> <config out> <name> <image> <inf> <kind> ...\n");
        return 1;
    }
    keys.Cap = cfg.Cap = 4UL * 1024 * 1024;
    keys.Len = cfg.Len = 0;
    keys.Over = cfg.Over = 0;
    keys.Last[0] = cfg.Last[0] = '\0';
    keys.Text = (char *)malloc(keys.Cap);
    cfg.Text = (char *)malloc(cfg.Cap);
    if (keys.Text == NULL || cfg.Text == NULL) {
        fprintf(stderr, "rdcukeys: out of memory\n");
        return 1;
    }
    keys.Text[0] = cfg.Text[0] = 0;
    put(&keys, "; rdcuboot.sys's key list, made by rdcukeys from the package's nt3-4\\ INFs\r\n");
    for (i = 3; i < argc; i += 4) {
        NTI_INF inf;
        size_t len = 0;
        char *text = slurp(argv[i + 2], &len);
        int kind = rdcuk_kind(argv[i + 3]);
        if (text == NULL) {
            fprintf(stderr, "rdcukeys: %s not read\n", argv[i + 2]);
            return 1;
        }
        if (kind < 0) {
            fprintf(stderr, "rdcukeys: %s is no kind (uhci, ohci, xhci, ehci, host, child)\n", argv[i + 3]);
            return 1;
        }
        if (!inst_nt_inf_load(&inf, text, len)) {
            fprintf(stderr, "rdcukeys: out of memory reading %s\n", argv[i + 2]);
            return 1;
        }
        if (!inst_nt_drv_read(&inf, argv[i], argv[i + 1], kind, &d)) {
            fprintf(stderr, "rdcukeys: %s: the INF reader refused it (error %d)\n", argv[i + 2], d.Error);
            return 1;
        }
        if (!rdcuk_driver(&keys, NULL, &d, why, sizeof(why))) {
            fprintf(stderr, "rdcukeys: %s: %s\n", argv[i + 2], why);
            return 1;
        }
        inst_nt_inf_free(&inf);
        free(text);
    }
    if (!rdcuk_waits(&keys, &cfg, why, sizeof(why))) {
        fprintf(stderr, "rdcukeys: %s\n", why);
        return 1;
    }
    if (keys.Over || cfg.Over || !spill(argv[1], &keys) || !spill(argv[2], &cfg)) {
        fprintf(stderr, "rdcukeys: the outputs not written\n");
        return 1;
    }
    printf("rdcukeys: %lu bytes of key list, %lu of [Config.wdmhost]\n", (unsigned long)keys.Len,
           (unsigned long)cfg.Len);
    return 0;
}
#endif
