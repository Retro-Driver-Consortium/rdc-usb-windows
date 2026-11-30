/*
 * Converter source contract through simulated package I/O.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <string.h>
#include "../bootconv/rdcubio.h"

static unsigned checks, failures;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures;     printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static char manifest[4096], sums[4096];
static unsigned rejectCatalog, corruptRole, wrongWidth, replaceManifest;
static unsigned opened, released;
static unsigned char contents[RDCUB_R_KEYS + 1];
static RDCUB_SOURCE source;

static void hashText(const unsigned char *data, size_t size, char out[65])
{
    static const char digit[] = "0123456789abcdef";
    RDCUB_HASH hash;
    unsigned i;
    RdcubSha256(data, size, hash);
    for (i = 0; i < sizeof(hash); ++i) {
        out[i * 2] = digit[hash[i] >> 4];
        out[i * 2 + 1] = digit[hash[i] & 15];
    }
    out[64] = 0;
}

static void makePackage(void)
{
    unsigned role;
    char path[RDCUB_PATH], hash[65];
    strcpy(manifest, "RDCU-SOURCES 1\r\n[X86]\r\n");
    sums[0] = 0;
    for (role = 1; role <= RDCUB_R_KEYS; ++role) {
        const char *name;
        if (role == RDCUB_MANIFEST ||
            !RdcubSourcePath(RDCUB_NTX86, role, path)) continue;
        contents[role] = (unsigned char)role;
        hashText(&contents[role], 1, hash);
        name = strrchr(path, '/') + 1;
        if (role == RDCUB_FRONT) name = "LAUNCHER";
        if (role == RDCUB_WORKER) name = "WORKER";
        sprintf(manifest + strlen(manifest), "file %s %s %s\r\n", name, hash, path);
        sprintf(sums + strlen(sums), "%s  %s\r\n", hash, path);
    }
    hashText((const unsigned char *)manifest, strlen(manifest), hash);
    sprintf(sums + strlen(sums), "%s  BOOT/CONVERT/SOURCES.TXT\r\n", hash);
}

static int openFile(void *context, const char *path, RDCUB_VIEW *view)
{
    unsigned role;
    static const unsigned char other = 255;
    char expected[RDCUB_PATH];
    (void)context;
    if (!strcmp(path, "SHA256.TXT")) {
        view->Data = (const unsigned char *)sums;
        view->Size = strlen(sums);
    } else if (!strcmp(path, "BOOT/CONVERT/SOURCES.TXT")) {
        view->Data = (const unsigned char *)manifest;
        view->Size = strlen(manifest) - replaceManifest;
    } else {
        for (role = 1; role <= RDCUB_R_KEYS; ++role)
            if (RdcubSourcePath(RDCUB_NTX86, role, expected) && !strcmp(path, expected))
                break;
        if (role > RDCUB_R_KEYS) return 0;
        view->Data = role == corruptRole ? &other : &contents[role];
        view->Size = 1;
    }
    ++opened;
    return 1;
}

static void release(void *context, RDCUB_VIEW view)
{
    (void)context;
    (void)view;
    ++released;
}

static int machine(void *context, unsigned role, RDCUB_VIEW view)
{
    (void)context;
    (void)view;
    if (role == RDCUB_WORKER && wrongWidth) return RDCUB_AMD64;
    if (role == RDCUB_FRONT || role == RDCUB_WORKER || role == RDCUB_XHC ||
        role == RDCUB_HELPER) return RDCUB_X86;
    return 0;
}

static int catalog(void *context, const RDCUB_SOURCE *inventory, const RDCUB_VIEW *views)
{
    (void)context;
    (void)views;
    CHECK(inventory->Family == RDCUB_NTX86 && inventory->Count == 8);
    return !rejectCatalog;
}

static int verify(unsigned family)
{
    static const RDCUB_PACKAGE_IO io = {0, openFile, 0, release, machine, catalog};
    int ok;
    opened = released = 0;
    ok = RdcubReadSources(&io, family, RDCUB_XHCI, &source);
    CHECK(opened == released);
    if (!ok) CHECK(!source.Count && !source.Proof);
    return ok;
}

static void put16(unsigned char *data, unsigned value)
{
    data[0] = (unsigned char)value;
    data[1] = (unsigned char)(value >> 8);
}

static void put32(unsigned char *data, unsigned value)
{
    put16(data, value);
    put16(data + 2, value >> 16);
}

static void imageChecks(void)
{
    unsigned char bytes[512], *pe = bytes + 64, *opt = pe + 24;
    unsigned char *section = opt + 224, *tree = bytes + 352;
    RDCUB_VIEW image, resource;
    const char name[] = "RDCUKEYS";
    unsigned i;
    memset(bytes, 0, sizeof(bytes));
    image.Data = bytes;
    image.Size = sizeof(bytes);
    put16(bytes, 0x5a4d);
    put32(bytes + 60, 64);
    put32(pe, 0x4550);
    put16(pe + 4, 0x14c);
    put16(pe + 6, 1);
    put16(pe + 20, 224);
    put16(opt, 0x10b);
    put16(opt + 68, 1);
    CHECK(RdcubSourceMachine(0, RDCUB_PROVIDER, image) == RDCUB_X86);
    CHECK(RdcubSourceMachine(0, RDCUB_WORKER, image) == -1);
    put16(opt + 68, 3);
    put16(pe + 4, 0x8664);
    put16(opt, 0x20b);
    CHECK(RdcubSourceMachine(0, RDCUB_WORKER, image) == RDCUB_AMD64);
    put16(pe + 4, 0x14c);
    CHECK(RdcubSourceMachine(0, RDCUB_WORKER, image) == -1);
    put16(opt, 0x10b);
    put32(opt + 92, 3);
    put32(opt + 112, 0x1000);
    put32(opt + 116, 112);
    put32(section + 12, 0x1000);
    put32(section + 16, 112);
    put32(section + 20, 352);

    /* Resource levels are type, name and language. */
    put16(tree + 14, 1);
    put32(tree + 16, 10);
    put32(tree + 20, 0x80000018u);
    put16(tree + 24 + 12, 1);
    put32(tree + 40, 0x80000058u);
    put32(tree + 44, 0x80000030u);
    put16(tree + 48 + 14, 1);
    put32(tree + 64, 0x409);
    put32(tree + 68, 72);
    put32(tree + 72, 0x1000 + 106);
    put32(tree + 76, 2);
    put16(tree + 88, sizeof(name) - 1);
    for (i = 0; i < sizeof(name) - 1; ++i) put16(tree + 90 + 2 * i, name[i]);
    tree[106] = 0xaa;
    CHECK(RdcubSourceResource(0, image, name, &resource) &&
          resource.Size == 2 && resource.Data[0] == 0xaa);
    CHECK(!RdcubSourceResource(0, image, "RDCUXHCI", &resource));
    put32(tree + 76, 7);
    CHECK(!RdcubSourceResource(0, image, name, &resource));
    put32(tree + 76, 2);
    image.Size = 463;
    CHECK(!RdcubSourceResource(0, image, name, &resource));

    put32(pe, 0x454c);
    put16(pe + 8, 2);
    put16(pe + 10, 4);
    CHECK(RdcubSourceMachine(0, RDCUB_VXD, image) == RDCUB_X86);
    put16(pe + 10, 0);
    CHECK(RdcubSourceMachine(0, RDCUB_VXD, image) == -1);
}

static int reference(const char *text, unsigned family, unsigned role)
{
    RDCUB_VIEW view;
    view.Data = (const unsigned char *)text;
    view.Size = strlen(text);
    return RdcubCatalogReference(view, family, role);
}

static void catalogReferences(void)
{
    const char *oem = "[Files.scsi.rdcuxhci]\r\ncatalog = d1, rdcuxhci.cat\r\n";
    CHECK(reference(oem, RDCUB_NTX86, RDCUB_OEM));
    CHECK(!reference(oem, RDCUB_NT31, RDCUB_OEM));
    CHECK(reference("[Files.scsi.rdcuwdm]\r\ndriver = d1, wdmhost.sys\r\n",
                    RDCUB_NT31, RDCUB_OEM));
    CHECK(!reference("[Defaults]\r\nscsi = rdcuwdm\r\n", RDCUB_NT31, RDCUB_OEM));
    CHECK(!reference("[Files.scsi.rdcuxhci]\r\ncatalog = d2, rdcuxhci.cat\r\n",
                     RDCUB_NTX64, RDCUB_OEM));
    CHECK(reference("[version]\r\n\tCatalogFile\t= RDCUXHCI.CAT ; comment\r\n",
                    RDCUB_NTX86, RDCUB_INF));
    CHECK(!reference("[Version]\r\nCatalogFile=other.cat\r\n", RDCUB_NTX86, RDCUB_INF));
    CHECK(!reference("[Version]\r\nCatalogFile=rdcuxhci.cat\r\n"
                     "CatalogFile.NTx86=other.cat\r\n", RDCUB_NTX86, RDCUB_INF));
    CHECK(!reference("[Strings]\r\nCatalogFile=rdcuxhci.cat\r\n", RDCUB_NTX86, RDCUB_INF));
}

#include "bootcatalog_fixture.h"

static int fixtureSip(void *context, const RDCUB_INPUT *input, RDCUB_VIEW tag)
{
    const char *s = input->Role == RDCUB_XHC ? "A9993E364706816ABA3E25717850C26C9CD0D89D" :
                                             "589C22335A381F122D129225F5C0BA3056ED5811";
    size_t i;
    if (*(int *)context || tag.Size != 82) return 0;
    for (i = 0; i < 40; ++i)
        if (tag.Data[2 * i] != (unsigned char)s[i] || tag.Data[2 * i + 1]) return 0;
    return !tag.Data[80] && !tag.Data[81];
}

static void catalogMembers(void)
{
    RDCUB_VIEW whole, standard;
    int changed = 0;
    memset(&source, 0, sizeof(source));
    source.Count = 2;
    source.Input[0].Role = RDCUB_XHC;
    source.Input[1].Role = RDCUB_OEM;
    strcpy(source.Input[0].Path, "BOOT/SETUP-NT/X64/RDCUXHCI.SYS");
    strcpy(source.Input[1].Path, "BOOT/SETUP-NT/X64/TXTSETUP.OEM");
    RdcubSha256((const unsigned char *)"abc", 3, source.Input[0].Actual);
    RdcubSha256((const unsigned char *)"def", 3, source.Input[1].Actual);
    whole.Data = wholeCatalog;
    whole.Size = sizeof(wholeCatalog);
    standard.Data = standardCatalog;
    standard.Size = sizeof(standardCatalog);
    CHECK(RdcubCatalogDigests(whole, &source));
    CHECK(!RdcubCatalogDigests(standard, &source));
    CHECK(RdcubCatalogMembers(standard, &source, fixtureSip, &changed));
    CHECK(!RdcubCatalogMembers(whole, &source, fixtureSip, &changed));
    changed = 1;
    CHECK(!RdcubCatalogMembers(standard, &source, fixtureSip, &changed));
    changed = 0;
    standardCatalog[sizeof(standardCatalog) - 9] ^= 1;
    CHECK(!RdcubCatalogMembers(standard, &source, fixtureSip, &changed));
    standardCatalog[sizeof(standardCatalog) - 9] ^= 1;
    source.Input[0].Actual[0] ^= 1;
    CHECK(!RdcubCatalogDigests(whole, &source));
    source.Input[0].Actual[0] ^= 1;
    source.Count = 1;
    CHECK(!RdcubCatalogDigests(whole, &source));
    CHECK(RdcubCatalogMembers(standard, &source, fixtureSip, &changed));
    source.Count = 2;
    strcpy(source.Input[1].Path, source.Input[0].Path);
    CHECK(!RdcubCatalogDigests(whole, &source));
    strcpy(source.Input[1].Path, "BOOT/SETUP-NT/X64/TXTSETUP.OEM");
    --whole.Size;
    CHECK(!RdcubCatalogDigests(whole, &source));
}

static void hostedInventory(void)
{
    static const char keys[] =
        "K WDMHOST\\Drivers\\rdcuxhci\r\n"
        "M HardwareIds PCI\\CC_0C0330|PCI\\VEN_1234\r\n"
        "D @ ff00ff00\r\n"
        "B Settings 0180\r\n"
        "K WDMHOST\r\n"
        "D BootQuietMs fa0\r\n"
        "D BootWaitMs 2710\r\n";
    RDCUB_VIEW view;
    static RDCUB_ROW rows[3];
    unsigned count;
    view.Data = (const unsigned char *)keys;
    view.Size = sizeof(keys) - 1;
    CHECK(RdcubHostedRows(view, rows, 3, &count) && count == 3);
    CHECK(!strcmp(rows[0].Target.Path, "Services\\WDMHOST\\Drivers\\rdcuxhci"));
    CHECK(rows[0].New.Type == RDCUB_MULTI && rows[0].New.Size == 56 &&
          !memcmp(rows[0].New.Bytes + 52, "\0\0\0", 4));
    CHECK(!rows[1].Target.Name[0] && rows[1].New.Type == RDCUB_DWORD &&
          rows[1].New.Bytes[2] == 0 && rows[1].New.Bytes[3] == 0xff);
    CHECK(rows[2].New.Type == RDCUB_BINARY && rows[2].New.Size == 2 &&
          rows[2].New.Bytes[1] == 0x80);
    CHECK(!RdcubHostedRows(view, rows, 2, &count) && !count);
    view.Size -= 10;
    CHECK(!RdcubHostedRows(view, rows, 3, &count) && !count);
}

static void platformExports(void)
{
    CHECK(RdcubCheckedWidth(RDCUB_X86, 0, 0, 0, 0) == RDCUB_X86);
    CHECK(RdcubCheckedWidth(RDCUB_X86, 1, 0, 0, 0) == 0);
    CHECK(RdcubCheckedWidth(RDCUB_X86, 1, 1, 0, 0) == RDCUB_X86);
    CHECK(RdcubCheckedWidth(RDCUB_X86, 0, 0, 1, 1) == 0);
    CHECK(RdcubCheckedWidth(RDCUB_AMD64, 1, 1, 0, 0) == 0);
    CHECK(RdcubCheckedWidth(RDCUB_AMD64, 1, 1, 1, 1) == RDCUB_AMD64);
    CHECK(RdcubCheckedWidth(RDCUB_AMD64, 1, 1, 1, 0) == RDCUB_AMD64);
}

static void ntDiskLinks(void)
{
    static const char live[] =
        "\\device\\harddisk12\\partition3\0\\Device\\Harddisk0\\Partition1\0";
    static const char whole[] = "\\Device\\Harddisk12\\Partition0";
    static const char maxDisk[] = "\\Device\\Harddisk4294967295\\Partition1";
    static const char *const bad[] = {
        "", "\\Device\\HarddiskVolume1", "\\Device\\CdRom0",
        "\\Device\\Harddisk4294967296\\Partition1",
        "\\Device\\Harddisk1\\Partition4294967296",
        "\\Device\\Harddisk01\\Partition1", "\\Device\\Harddisk1\\Partition01",
        "\\Device\\Harddisk-1\\Partition1", "\\Device\\Harddisk1\\Partition",
        "\\Device\\Harddisk1\\Partition1\\extra", "\\Device\\Harddisk1x\\Partition1"
    };
    unsigned disk = 0, part = 0, i;
    CHECK(RdcubNtDiskLink(live, sizeof(live), &disk, &part) && disk == 12 && part == 3);
    CHECK(RdcubNtDiskLink(whole, sizeof(whole), &disk, &part) && disk == 12 && !part);
    CHECK(RdcubNtDiskLink(maxDisk, sizeof(maxDisk), &disk, &part) &&
          disk == 0xffffffffu && part == 1);
    CHECK(!RdcubNtDiskLink(whole, sizeof(whole) - 1, &disk, &part));
    for (i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i)
        CHECK(!RdcubNtDiskLink(bad[i], strlen(bad[i]) + 1, &disk, &part));
    CHECK(disk == 0xffffffffu && part == 1);
}

int main(void)
{
    char *line, last[96];
    makePackage();
    CHECK(verify(RDCUB_NTX86));
    {
        char path[RDCUB_PATH], hash[65], *manifestSum;
        int scoped;
#ifdef RDCU_SCOPE_98UP
        CHECK(!RdcubFamily(RDCUB_OS_NT4, RDCUB_X86));
        CHECK(!RdcubFamilyFolder(RDCUB_NT4));
        CHECK(!RdcubSourcePath(RDCUB_NT4, RDCUB_PROVIDER, path));
        scoped = 1;
#else
        CHECK(RdcubFamily(RDCUB_OS_NT4, RDCUB_X86) == RDCUB_NT4);
        CHECK(RdcubFamilyFolder(RDCUB_NT4) != NULL);
        CHECK(RdcubSourcePath(RDCUB_NT4, RDCUB_PROVIDER, path));
        scoped = 0;
#endif
        CHECK(RdcubFamily(RDCUB_OS_2003, RDCUB_X86) == RDCUB_NTX86);
        CHECK(RdcubFamily(RDCUB_OS_2003, RDCUB_AMD64) == RDCUB_NTX64);
        CHECK(RdcubFamilyFolder(RDCUB_NTX86) != NULL);
        strcat(manifest, "[NT4]\r\n");
        hashText((const unsigned char *)manifest, strlen(manifest), hash);
        manifestSum = sums + strlen(sums) - strlen("  BOOT/CONVERT/SOURCES.TXT\r\n") - 64;
        memcpy(manifestSum, hash, 64);
        CHECK(verify(RDCUB_NTX86) == !scoped);
        makePackage();
        CHECK(verify(RDCUB_NTX86));
    }
    CHECK(source.Proof == (RDCUB_VERIFIED | RDCUB_CATALOG));
    CHECK(!verify(RDCUB_NTX64));
    rejectCatalog = 1;
    CHECK(!verify(RDCUB_NTX86));
    rejectCatalog = 0;
    corruptRole = RDCUB_XHC;
    CHECK(!verify(RDCUB_NTX86));
    corruptRole = 0;
    wrongWidth = 1;
    CHECK(!verify(RDCUB_NTX86));
    wrongWidth = 0;
    replaceManifest = 1;
    CHECK(!verify(RDCUB_NTX86));
    replaceManifest = 0;
    line = strstr(sums, "\r\n");
    CHECK(line != 0);
    if (line) {
        strcpy(last, sums + strlen(sums) - strlen("BOOT/CONVERT/SOURCES.TXT\r\n") - 66);
        last[66] = 'b';
        strcat(sums, last);
        CHECK(!verify(RDCUB_NTX86));
        makePackage();
        sums[66] = 'b';
        CHECK(verify(RDCUB_NTX86));
        memmove(sums, line + 2, strlen(line + 2) + 1);
        CHECK(!verify(RDCUB_NTX86));
    }
    makePackage();
    strcat(sums, "bad sha  ../../../BOOT\r\n");
    CHECK(!verify(RDCUB_NTX86));
    makePackage();
    strcat(manifest, "[X86]\r\n");
    CHECK(!verify(RDCUB_NTX86));
    makePackage();
    manifest[0] = 'x';
    CHECK(!verify(RDCUB_NTX86));
    makePackage();
    line = strstr(manifest, "file ");
    CHECK(line != 0);
    if (line) *line = 0;
    CHECK(!verify(RDCUB_NTX86));
    imageChecks();
    catalogReferences();
    catalogMembers();
    hostedInventory();
    platformExports();
    ntDiskLinks();
    printf("%u checks, %u failures\n", checks, failures);
    return failures != 0;
}
