/*
 * test_ntboot.c - the host test of rdcubtp.c, the pure part of rdcuboot.sys,
 * the boot piece of NT 3.1 to 4.0's driver disk under rdc-winwdm (design
 * record 0068, section 7; roadmap questions 1689 to 1698): the resource
 * name of a carried file, the resource walk over built and planted
 * images, the key list's lines, the order with the host, the kind of
 * start, the hosted keyboard port, ConnectMultiplePorts, WDMHOST.SYS's
 * path beside the piece and its provider mark, and the piece's own image
 * base where DriverStart is 0.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include <string.h>
#include "../ntboot/rdcubtp.h"
#include "test_harness.h"

static unsigned char img[0x1000];

static void put16(unsigned long at, unsigned long v) { img[at] = (unsigned char)v; img[at + 1] = (unsigned char)(v >> 8); }
static void put32(unsigned long at, unsigned long v) { put16(at, v & 0xFFFF); put16(at + 2, v >> 16); }

#define RES 0x200UL

/* An image with one RCDATA resource named `name`, its data `bytes` at
 * 0x400, as rc and the linker lay one out. */
static void build(const char *name, const char *bytes)
{
    unsigned long i, n = (unsigned long)strlen(name);
    memset(img, 0, sizeof(img));
    img[0] = 'M'; img[1] = 'Z';
    put32(0x3C, 0x40);
    put32(0x40, 0x00004550UL);
    put16(0x40 + 24, 0x10B);
    put32(0x40 + 24 + 92, 16);
    put32(0x40 + 24 + 96 + 16, RES);
    put32(0x40 + 24 + 96 + 20, 0x100);
    /* the root: one ID entry, RT_RCDATA, a directory at 0x18 */
    put16(RES + 14, 1);
    put32(RES + 16, RDCUB_RT_RCDATA);
    put32(RES + 20, 0x80000000UL | 0x18);
    /* the type: one named entry, its name at 0x60, a directory at 0x30 */
    put16(RES + 0x18 + 12, 1);
    put32(RES + 0x18 + 16, 0x80000000UL | 0x60);
    put32(RES + 0x18 + 20, 0x80000000UL | 0x30);
    /* the name: one language, 0x409, its data entry at 0x48 */
    put16(RES + 0x30 + 14, 1);
    put32(RES + 0x30 + 16, 0x409);
    put32(RES + 0x30 + 20, 0x48);
    put32(RES + 0x48, 0x400);
    put32(RES + 0x48 + 4, (unsigned long)strlen(bytes));
    put16(RES + 0x60, n);
    for (i = 0; i < n; ++i) put16(RES + 0x62 + i * 2, (unsigned char)name[i]);
    memcpy(img + 0x400, bytes, strlen(bytes));
}

static int find(const char *name, unsigned long size, const unsigned char **data, unsigned long *got)
{
    return RdcubResFind(img, size, RDCUB_RT_RCDATA, name, data, got);
}

static void resources(void)
{
    const unsigned char *data = 0;
    unsigned long got = 0;
    char out[16];
    CHECK(RdcubResName("rdcuxhci.sys", out, sizeof(out)) && !strcmp(out, "RDCUXHCI"), "rdcuxhci.sys is RDCUXHCI");
    CHECK(RdcubResName("HIDCLASS.SYS", out, sizeof(out)) && !strcmp(out, "HIDCLASS"), "HIDCLASS.SYS is HIDCLASS");
    CHECK(RdcubResName("usbd", out, sizeof(out)) && !strcmp(out, "USBD"), "a name with no extension");
    CHECK(!RdcubResName("123456789.sys", out, sizeof(out)), "a stem of nine refused");
    CHECK(!RdcubResName("a.sys.x", out, sizeof(out)) && !RdcubResName(".sys", out, sizeof(out)), "two dots, no stem refused");
    CHECK(!RdcubResName("a.", out, sizeof(out)) && !RdcubResName("a.abcd", out, sizeof(out)), "no extension after a dot, four refused");
    CHECK(!RdcubResName("a b.sys", out, sizeof(out)) && !RdcubResName("rdcuxhci.sys", out, 8), "a space refused, no room refused");

    build("RDCUXHCI", "MZimage");
    CHECK(find("RDCUXHCI", sizeof(img), &data, &got) && got == 7 && data == img + 0x400, "the resource found by its name");
    CHECK(find("rdcuxhci", sizeof(img), &data, &got), "the name matched without case");
    CHECK_EQ(got, 7, "the data entry's size");
    CHECK(!find("RDCUXHC", sizeof(img), &data, &got) && !find("RDCUXHCIX", sizeof(img), &data, &got), "a shorter or longer name not found");
    CHECK(!RdcubResFind(img, sizeof(img), 3, "RDCUXHCI", &data, &got), "another type not found");
    CHECK(!find("RDCUXHCI", 0x406, &data, &got), "data past the image refused");
    CHECK(!find("RDCUXHCI", 0x280, &data, &got), "a resource section past the image refused");
    /* Planted faults, each refused rather than followed. */
    build("RDCUXHCI", "MZimage");
    put32(RES + 20, 0x18);
    CHECK(!find("RDCUXHCI", sizeof(img), &data, &got), "a type entry that is no directory refused");
    build("RDCUXHCI", "MZimage");
    put32(RES + 0x18 + 20, 0x80000000UL | 0x7FFFFFF0UL);
    CHECK(!find("RDCUXHCI", sizeof(img), &data, &got), "a directory offset past the section refused");
    build("RDCUXHCI", "MZimage");
    put32(RES + 0x30 + 20, 0x80000000UL | 0x30);
    CHECK(!find("RDCUXHCI", sizeof(img), &data, &got), "a language entry that points back to a directory refused");
    build("RDCUXHCI", "MZimage");
    put16(RES + 0x60, 0x7000);
    CHECK(!find("RDCUXHCI", sizeof(img), &data, &got), "a name longer than the section refused");
    build("RDCUXHCI", "MZimage");
    put16(RES + 0x18 + 12, 0x2000);
    CHECK(!find("RDCUXHCI", sizeof(img), &data, &got), "a count of entries past the section refused");
    build("RDCUXHCI", "MZimage");
    img[0x40] = 'X';
    CHECK(!find("RDCUXHCI", sizeof(img), &data, &got), "no PE signature refused");
    build("RDCUXHCI", "MZimage");
    put32(0x40 + 24 + 92, 2);
    CHECK(!find("RDCUXHCI", sizeof(img), &data, &got), "no resource directory entry refused");
    build("RDCUXHCI", "MZimage");
    put32(RES + 0x48 + 4, 0);
    CHECK(!find("RDCUXHCI", sizeof(img), &data, &got), "empty data refused");
}

static void keys(void)
{
    static const char text[] =
        "; the hosted drivers\r\n"
        "K WDMHOST\\Drivers\\RDCUXHCI\r\n"
        "X ImagePath \\SystemRoot\\System32\\drivers\\rdcuxhci.sys\r\n"
        "M HardwareIds PCI\\CC_0C0330|USB\\ROOT_HUB30\r\n"
        "\r\n"
        "D BootWaitMs 2710\r\n"
        "S @ text with spaces\r\n"
        "S Empty\r\n";
    RDCUB_KEYLINE l;
    unsigned long pos = 0, len = sizeof(text) - 1;
    CHECK(RdcubKeysNext(text, len, &pos, &l) == 1 && l.Kind == RDCUB_KEY_KEY && l.TextLength == 24 &&
          !strncmp(l.Text, "WDMHOST\\Drivers\\RDCUXHCI", 24), "a key line, the comment passed over");
    CHECK(RdcubKeysNext(text, len, &pos, &l) == 1 && l.Kind == RDCUB_KEY_EXPAND && l.NameLength == 9 &&
          !strncmp(l.Name, "ImagePath", 9) && l.TextLength == 41, "an expandable string");
    CHECK(RdcubKeysNext(text, len, &pos, &l) == 1 && l.Kind == RDCUB_KEY_MULTI && l.TextLength == 28, "a multi string");
    CHECK(RdcubKeysNext(text, len, &pos, &l) == 1 && l.Kind == RDCUB_KEY_DWORD && l.Dword == 10000, "a DWORD in hex, the empty line passed over");
    CHECK(RdcubKeysNext(text, len, &pos, &l) == 1 && l.Kind == RDCUB_KEY_SZ && l.NameLength == 0 &&
          l.TextLength == 16, "the default value");
    CHECK(RdcubKeysNext(text, len, &pos, &l) == 1 && l.Kind == RDCUB_KEY_SZ && l.TextLength == 0, "an empty string");
    CHECK(RdcubKeysNext(text, len, &pos, &l) == 0, "the end");
    pos = 0;
    CHECK(RdcubKeysNext("D Bad 12345678Z\r\n", 17, &pos, &l) == -1 && pos == 0, "a DWORD that is no hex refused");
    pos = 0;
    CHECK(RdcubKeysNext("D Big 123456789\r\n", 17, &pos, &l) == -1, "a DWORD of nine digits refused");
    pos = 0;
    CHECK(RdcubKeysNext("Q Name x\r\n", 10, &pos, &l) == -1 && RdcubKeysNext("Kx\r\n", 4, &pos, &l) == -1, "an unknown form refused");
    pos = 0;
    CHECK(RdcubKeysNext("S  x\r\n", 6, &pos, &l) == -1, "a value with no name refused");
    {
        unsigned char b[4] = { 0, 0, 0, 0 };
        pos = 0;
        CHECK(RdcubKeysNext("B Controller 01fF\r\n", 19, &pos, &l) == 1 && l.Kind == RDCUB_KEY_BINARY &&
                  RdcubKeyBytes(&l, b, 4) == 2 && b[0] == 1 && b[1] == 0xFF && b[2] == 0,
              "a binary value, two digits a byte, either case");
        CHECK(RdcubKeyBytes(&l, b, 1) == -1, "binary bytes past the room refused");
        pos = 0;
        CHECK(RdcubKeysNext("B Odd 012\r\n", 11, &pos, &l) == -1 && pos == 0, "an odd count of digits refused");
        pos = 0;
        CHECK(RdcubKeysNext("B Odd 0123", 9, &pos, &l) == -1, "an odd count at the text's end refused, nothing read past it");
        pos = 0;
        CHECK(RdcubKeysNext("B Bad 0g\r\n", 10, &pos, &l) == -1, "a binary digit that is no hex refused");
        pos = 0;
        CHECK(RdcubKeysNext("B Empty\r\n", 9, &pos, &l) == -1, "a binary value with no byte refused");
        pos = 0;
        CHECK(RdcubKeysNext("S Text 01\r\n", 11, &pos, &l) == 1 && RdcubKeyBytes(&l, b, 4) == -1,
              "the bytes of a line that is not binary refused");
    }
}

/* A minimal x86 PE32 native image of two sections in img[0..0x600), and
 * each way RdcubDriverImage refuses one. */
static void driverImage(void)
{
    memset(img, 0, sizeof(img));
    img[0] = 'M'; img[1] = 'Z';
    put32(0x3C, 0x80);
    put32(0x80, 0x00004550UL);
    put16(0x84, 0x14C);
    put16(0x86, 2);
    put16(0x80 + 20, 224);
    put16(0x98, 0x10B);
    put16(0x98 + 68, 1);
    /* the section headers at 0x98 + 224 = 0x178 */
    put32(0x178 + 16, 0x200); put32(0x178 + 20, 0x200);
    put32(0x1A0 + 16, 0x200); put32(0x1A0 + 20, 0x400);
}

static void driverImages(void)
{
    driverImage();
    CHECK(RdcubDriverImage(img, 0x600), "a whole x86 native PE32 image taken");
    CHECK(!RdcubDriverImage(img, 0x5FF), "its last section cut by a byte refused");
    CHECK(!RdcubDriverImage(img, 0x1C0), "a file cut inside its section headers refused");
    CHECK(!RdcubDriverImage(img, 0x90), "a file cut inside its optional header refused");
    put16(0x84, 0x8664);
    CHECK(!RdcubDriverImage(img, 0x600), "another machine refused");
    driverImage();
    put16(0x98, 0x20B);
    CHECK(!RdcubDriverImage(img, 0x600), "PE32+ refused");
    driverImage();
    put16(0x98 + 68, 2);
    CHECK(!RdcubDriverImage(img, 0x600), "a program's subsystem refused");
    driverImage();
    put16(0x86, 0);
    CHECK(!RdcubDriverImage(img, 0x600), "no section refused");
    driverImage();
    put32(0x80, 0x00004551UL);
    CHECK(!RdcubDriverImage(img, 0x600), "no PE signature refused");
    driverImage();
    put32(0x3C, 0x5FF0);
    CHECK(!RdcubDriverImage(img, 0x600), "a PE header past the file refused");
    driverImage();
    img[0] = 'X';
    CHECK(!RdcubDriverImage(img, 0x600) && !RdcubDriverImage(0, 0x600), "no MZ, no file refused");
}

static void decisions(void)
{
    static const unsigned short good[] = { '\\', 'D', 'r', 'i', 'v', 'e', 'r', '\\', 'R', 'D', 'C', 'U', 'H', 'D', 'U' };
    static const unsigned short other[] = { '\\', 'D', 'r', 'i', 'v', 'e', 'r', '\\', 'i', '8', '0', '4', '2', 'p', 'r', 't' };
    static const unsigned short path[] = { '\\', 'D', 'e', 'v', 'i', 'c', 'e', '\\', 'F', 'l', 'o', 'p', 'p', 'y', '0', '\\',
                                           'r', 'd', 'c', 'u', 'b', 'o', 'o', 't', '.', 's', 'y', 's' };
    unsigned short out[64];
    unsigned char file[64];
    unsigned long i;
    const unsigned long missing = 0xC0000034UL;
    const unsigned long missingPath = 0xC000003AUL;
    const unsigned long noDevice = 0xC000000EUL;
    const unsigned long denied = 0xC0000022UL;
    int map, start;

    start = RdcubStartKind(0, missingPath, 0, 0, &map);
    CHECK(start == RDCUB_START_LATE && map == RDCUB_KEYBOARD_PRESENT &&
              RdcubOrder(0, start) == RDCUB_HOST_LOAD && RdcubKeyboardLend(start, map),
          "Setupdd and a connected keyboard give a late start that can lend");
    CHECK(RdcubOrder(1, start) == RDCUB_HOST_ASK, "late Setup asks an existing host");

    start = RdcubStartKind(0, missingPath, 0, missing, &map);
    CHECK(start == RDCUB_START_LATE && map == RDCUB_KEYBOARD_ABSENT &&
              RdcubOrder(0, start) == RDCUB_HOST_LOAD && !RdcubKeyboardLend(start, map) &&
              RdcubKeysWanted(start, 1, 0),
          "Setupdd alone is enough to write keys and load the host");

    start = RdcubStartKind(missing, missingPath, 0, 0, &map);
    CHECK(start == RDCUB_START_LATE && RdcubOrder(0, start) == RDCUB_HOST_LOAD &&
              RdcubKeysWanted(start, 1, 0) && RdcubKeyboardLend(start, map),
          "NT 3.1 Setup with only the keyboard map writes keys, loads the host and lends");

    start = RdcubStartKind(missing, 0, missing, 0, &map);
    CHECK(start == RDCUB_START_LATE && RdcubOrder(0, start) == RDCUB_HOST_LOAD &&
              !RdcubKeyboardLend(start, map),
          "installed demand start with only the system directory loads the host");

    start = RdcubStartKind(missing, noDevice, missing, 0, &map);
    CHECK(start == RDCUB_START_BOOT && map == RDCUB_KEYBOARD_ABSENT &&
              RdcubOrder(0, start) == RDCUB_HOST_LATER && RdcubOrder(1, start) == RDCUB_HOST_ASK &&
              !RdcubKeyboardLend(start, map) && RdcubKeysWanted(start, 0, 0),
          "installed boot before the boot device and map are available lets the host start independently");
    CHECK(RdcubStartKind(missingPath, missingPath, 0, missing, &map) == RDCUB_START_BOOT,
          "missing paths and a missing map value identify a boot start");
    CHECK(RdcubStartKind(missing, 0xC000000FUL, missing, 0, &map) == RDCUB_START_BOOT,
          "a missing driver directory also permits a boot start");

    start = RdcubStartKind(denied, 0, 0, 0, &map);
    CHECK(start == RDCUB_START_UNKNOWN && RdcubOrder(0, start) == RDCUB_HOST_LATER &&
              !RdcubKeysWanted(start, 0, 1) && !RdcubKeyboardLend(start, map) &&
              RdcubLateAsk(start, 300, 0, 1, 1) == 0,
          "unexpected Setupdd error overrides an open directory and a present map");
    CHECK(RdcubStartKind(missing, denied, missing, 0, &map) == RDCUB_START_UNKNOWN,
          "a directory error without a late signal leaves the start unknown");
    CHECK(RdcubStartKind(missing, missingPath, 0, denied, &map) == RDCUB_START_UNKNOWN,
          "a mapping error without a late signal leaves the start unknown");
    CHECK(RdcubStartKind(missing, denied, 0, 0, &map) == RDCUB_START_LATE,
          "a present map establishes a late start after a directory error");

    CHECK(RdcubKeyboardMapStatus(missing, 0) == RDCUB_KEYBOARD_ABSENT, "mapping key name absent");
    CHECK(RdcubKeyboardMapStatus(missingPath, 0) == RDCUB_KEYBOARD_ABSENT, "mapping open path absent");
    CHECK(RdcubKeyboardMapStatus(0, missingPath) == RDCUB_KEYBOARD_ABSENT, "mapping query path absent");
    CHECK(RdcubKeyboardMapStatus(denied, missing) == RDCUB_KEYBOARD_UNKNOWN, "mapping open denied");
    CHECK(RdcubKeyboardMapStatus(0, denied) == RDCUB_KEYBOARD_UNKNOWN, "mapping query denied");
    start = RdcubStartKind(0, missingPath, 0, 0x80000005UL, &map);
    CHECK(start == RDCUB_START_LATE && map == RDCUB_KEYBOARD_UNKNOWN &&
              !RdcubKeyboardLend(start, map) && RdcubOrder(0, start) == RDCUB_HOST_LOAD,
          "Setupdd keeps the start late despite a mapping query failure; lending stays off");
    CHECK(RdcubHostedPort(0x27, good, 15, "RDCUHDU") && RdcubHostedPort(0x27, good, 15, "rdcuhdu"), "the stand-in's port accepted");
    CHECK(!RdcubHostedPort(0x0B, good, 15, "RDCUHDU"), "FILE_DEVICE_KEYBOARD refused");
    CHECK(!RdcubHostedPort(0x27, other, 16, "RDCUHDU"), "i8042prt's port refused");
    CHECK(!RdcubHostedPort(0x27, good, 14, "RDCUHDU") && !RdcubHostedPort(0x27, good, 15, "RDCUHD"), "a name that differs in length refused");
    CHECK(!RdcubHostedPort(0x27, good, 15, "") && !RdcubHostedPort(0x27, 0, 15, "RDCUHDU"), "no service or no name refused");
    CHECK(!RdcubHostedPort(0x27, good, 7, "RDCUHDU"), "a name cut inside the prefix refused");
    CHECK(RdcubCmpWanted(0, 1, 1) && RdcubCmpWanted(1, 0, 1) && RdcubCmpWanted(1, 1, 0) && RdcubCmpWanted(1, 1, 2),
          "ConnectMultiplePorts written where absent, not a DWORD or not 1");
    CHECK(!RdcubCmpWanted(1, 1, 1), "left where it is 1");
    CHECK(RdcubKeysWanted(RDCUB_START_LATE, 1, 0) && RdcubKeysWanted(RDCUB_START_LATE, 0, 0) &&
              RdcubKeysWanted(RDCUB_START_LATE, -1, 0),
          "the key list written in a late start, whatever the Drivers key");
    CHECK(RdcubKeysWanted(RDCUB_START_BOOT, 0, 0), "at a boot start where the Drivers key is absent");
    CHECK(RdcubKeysWanted(RDCUB_START_BOOT, 1, 1) && RdcubKeysWanted(RDCUB_START_BOOT, -1, 1),
          "at a boot start where an earlier writing did not end whole");
    CHECK(!RdcubKeysWanted(RDCUB_START_BOOT, 1, 0) && !RdcubKeysWanted(RDCUB_START_BOOT, -1, 0),
          "not at a boot start where the Drivers key is there or not known and nothing is pending");
    CHECK(!RdcubKeysWanted(RDCUB_START_UNKNOWN, 0, 0) && !RdcubKeysWanted(RDCUB_START_UNKNOWN, 1, 1),
          "never where the start's kind is not known");
    CHECK(RdcubLateAsk(RDCUB_START_BOOT, 300, 0, 0, 0) == -1, "boot poll starts before files and host");
    CHECK(RdcubLateAsk(RDCUB_START_BOOT, 300, 0, 1, 0) == -1, "files before host: wait");
    CHECK(RdcubLateAsk(RDCUB_START_BOOT, 300, 0, 0, 1) == -1, "host before files: wait");
    CHECK(RdcubLateAsk(RDCUB_START_BOOT, 300, 0, 1, 1) == 1, "both available: ask");
    CHECK(RdcubLateAsk(RDCUB_START_BOOT, 300, 599, 1, 1) == 1, "last allowed poll asks");
    CHECK(RdcubLateAsk(RDCUB_START_BOOT, 300, 600, 1, 1) == 0, "deadline stops even if ready");
    CHECK(RdcubLateAsk(RDCUB_START_BOOT, 300, 600, 0, 0) == 0, "neither appears: stop");
    CHECK(RdcubLateAsk(RDCUB_START_BOOT, 0, 0, 1, 1) == 0, "zero disables");
    CHECK(RdcubLateAsk(RDCUB_START_LATE, 300, 0, 1, 1) == 0, "late start has no extra request");
    CHECK(RdcubLateAsk(RDCUB_START_UNKNOWN, 300, 0, 1, 1) == 0, "unknown start has no extra request");
    CHECK(RdcubLateAsk(RDCUB_START_BOOT, 1, 1, 0, 0) == -1 &&
          RdcubLateAsk(RDCUB_START_BOOT, 1, 2, 0, 0) == 0, "one second: two delays");
    CHECK(RdcubLateAsk(RDCUB_START_BOOT, 0xFFFFFFFFUL, 7199, 1, 1) == 1 &&
          RdcubLateAsk(RDCUB_START_BOOT, 0xFFFFFFFFUL, 7200, 1, 1) == 0, "maximum DWORD capped without overflow");
    CHECK(RdcubLateAsk(RDCUB_START_BOOT, 3600, 7200, 0, 0) == 0, "maximum configured budget ends");
    driverImages();
    CHECK(RdcubHostBeside(path, 28, out, 64) && out[16] == 'W' && out[26] == 'S' && out[27] == 0 && out[15] == '\\',
          "WDMHOST.SYS beside the piece");
    CHECK(!RdcubHostBeside(path + 16, 12, out, 64), "no folder: no path");
    CHECK(!RdcubHostBeside(path, 28, out, 27) && RdcubHostBeside(path, 28, out, 28), "no room refused, exact room taken");
    memset(file, 0, sizeof(file));
    for (i = 0; i < 21; ++i) file[3 + i * 2] = (unsigned char)"\\Device\\WdmHostImages"[i];
    CHECK(RdcubHostKnowsProvider(file, sizeof(file)), "the provider's name found at an odd offset");
    CHECK(!RdcubHostKnowsProvider(file, 44), "a file that ends inside the name");
    file[3 + 20 * 2] = 'Z';
    CHECK(!RdcubHostKnowsProvider(file, sizeof(file)), "a name that differs at its last character");
}

/* Memory as the system's: a span of `mem` standing at memBase, a read
 * outside it failing as a page that is not resident does. */
static unsigned char mem[0x8000];
static unsigned long memBase;
static int memReads;

static int readMem(void *context, unsigned long address, void *out, unsigned long bytes)
{
    (void)context;
    ++memReads;
    if (address < memBase || address - memBase > sizeof(mem) || bytes > sizeof(mem) - (address - memBase)) return 0;
    memcpy(out, mem + (address - memBase), bytes);
    return 1;
}

static void putImageAt(unsigned long off, unsigned long lfanew, unsigned long size)
{
    mem[off] = 'M';
    mem[off + 1] = 'Z';
    mem[off + 0x3C] = (unsigned char)lfanew;
    mem[off + 0x3D] = (unsigned char)(lfanew >> 8);
    memcpy(mem + off + lfanew, "PE\0\0", 4);
    mem[off + lfanew + 0x50] = (unsigned char)size;
    mem[off + lfanew + 0x51] = (unsigned char)(size >> 8);
    mem[off + lfanew + 0x52] = (unsigned char)(size >> 16);
}

/* The piece's own image (record 0068, section 3.1, item 1): at a boot
 * start of NT 3.51 and 4.0 DriverStart is 0 in DriverEntry; the piece
 * finds its image below its code, and its resources from there. */
static void ownImage(void)
{
    int how = 0;

    memset(mem, 0, sizeof(mem));
    memBase = 0x80400000UL;
    putImageAt(0x1000, 0x80, 0x6000);
    /* An embedded file's header on a page between the code and the image's
     * own, its SizeOfImage short of the code: passed over. */
    putImageAt(0x3000, 0xC8, 0x1000);
    CHECK(RdcubOwnBase(0, 0x80405123UL, 1024, readMem, 0, &how) == 0x80401000UL && how == RDCUB_OWN_WALK,
          "DriverStart 0: the image below the code, an embedded header passed over");
    how = 0;
    CHECK(RdcubOwnBase(0x80401000UL, 0x80405123UL, 1024, readMem, 0, &how) == 0x80401000UL && how == RDCUB_OWN_START,
          "DriverStart an image: taken as it is");
    how = 0;
    CHECK(RdcubOwnBase(0x80402000UL, 0x80405123UL, 1024, readMem, 0, &how) == 0x80401000UL && how == RDCUB_OWN_WALK,
          "DriverStart not an image: the walk");
    CHECK(RdcubOwnBase(0, 0x80406FFFUL, 1024, readMem, 0, &how) == 0x80401000UL &&
              RdcubOwnBase(0, 0x80407000UL, 1024, readMem, 0, &how) == 0,
          "the image's last byte inside it, the byte past its end not");
    CHECK(RdcubOwnBase(0, 0x80405123UL, 4, readMem, 0, &how) == 0 && RdcubOwnBase(0, 0x80405123UL, 5, readMem, 0, &how) == 0x80401000UL,
          "at most the pages given");
    memReads = 0;
    CHECK(RdcubOwnBase(0, 0x80409123UL, 1024, readMem, 0, &how) == 0 && memReads == 1,
          "a page that does not read ends the walk");
    memset(mem, 0, sizeof(mem));
    putImageAt(0x1000, 0xFFC, 0x6000);
    CHECK(RdcubOwnBase(0, 0x80405123UL, 1024, readMem, 0, &how) == 0, "e_lfanew at 0xFFC: not an image");
    memset(mem, 0, sizeof(mem));
    putImageAt(0x1000, 0xFF8, 0x6000);
    CHECK(RdcubOwnBase(0, 0x80405123UL, 1024, readMem, 0, &how) == 0x80401000UL, "e_lfanew at 0xFF8: an image");
    mem[0x1FF9] = 'Q';
    CHECK(RdcubOwnBase(0, 0x80405123UL, 1024, readMem, 0, &how) == 0, "no PE signature: not an image");
}

static void diskScan(void)
{
    CHECK(RdcubDiskScan(RDCUB_START_LATE, 1, 1, 1, 0x81000100UL, 0x81000000UL, 0x1000UL), "late scan");
    CHECK(!RdcubDiskScan(RDCUB_START_BOOT, 1, 1, 1, 0x81000100UL, 0x81000000UL, 0x1000UL), "boot start");
    CHECK(!RdcubDiskScan(RDCUB_START_UNKNOWN, 1, 1, 1, 0x81000100UL, 0x81000000UL, 0x1000UL), "unknown start");
    CHECK(!RdcubDiskScan(RDCUB_START_LATE, 0, 1, 1, 0x81000100UL, 0x81000000UL, 0x1000UL), "host not done");
    CHECK(!RdcubDiskScan(RDCUB_START_LATE, 1, 0, 1, 0x81000100UL, 0x81000000UL, 0x1000UL), "no name lookup");
    CHECK(!RdcubDiskScan(RDCUB_START_LATE, 1, 1, 0, 0x81000100UL, 0x81000000UL, 0x1000UL), "no object type");
    CHECK(!RdcubDiskScan(RDCUB_START_LATE, 1, 1, 1, 0x0UL, 0x81000000UL, 0x1000UL), "null entry");
    CHECK(!RdcubDiskScan(RDCUB_START_LATE, 1, 1, 1, 0x1UL, 0x0UL, 0x1000UL), "null image");
    CHECK(!RdcubDiskScan(RDCUB_START_LATE, 1, 1, 1, 0x81000000UL, 0x81000000UL, 0x0UL), "empty image");
    CHECK(RdcubDiskScan(RDCUB_START_LATE, 1, 1, 1, 0x81000000UL, 0x81000000UL, 0x1000UL), "first byte");
    CHECK(RdcubDiskScan(RDCUB_START_LATE, 1, 1, 1, 0x81000FFFUL, 0x81000000UL, 0x1000UL), "last byte");
    CHECK(!RdcubDiskScan(RDCUB_START_LATE, 1, 1, 1, 0x80FFFFFFUL, 0x81000000UL, 0x1000UL), "below image");
    CHECK(!RdcubDiskScan(RDCUB_START_LATE, 1, 1, 1, 0x81001000UL, 0x81000000UL, 0x1000UL), "past image");
    CHECK(!RdcubDiskScan(RDCUB_START_LATE, 1, 1, 1, 0xFFFFFF10UL, 0xFFFFFF00UL, 0x1000UL), "wrapped image");
}

static void diskLoad(void)
{
    unsigned short path[264];
    int kind, host, ref, type, present;
    for (kind = 1; kind <= 3; kind++)
        for (host = 0; host <= 1; host++)
            for (ref = 0; ref <= 1; ref++)
                for (type = 0; type <= 1; type++)
                    for (present = 0; present <= 1; present++)
                        CHECK(RdcubDiskLoad(kind, host, ref, type, present) ==
                              (kind == RDCUB_START_LATE && host && ref && type && !present), "disk load gate");
    CHECK(RdcubDiskPath(0, path, 264) &&
          !memcmp(path, L"\\Device\\Floppy0\\RDCUDISK.SYS", sizeof(L"\\Device\\Floppy0\\RDCUDISK.SYS")), "first floppy");
    CHECK(RdcubDiskPath(1, path, 264) &&
          !memcmp(path, L"\\Device\\Floppy1\\RDCUDISK.SYS", sizeof(L"\\Device\\Floppy1\\RDCUDISK.SYS")), "second floppy");
    CHECK(!RdcubDiskPath(2, path, 264), "no third candidate");
    CHECK(!RdcubDiskPath(0xFFFFFFFFUL, path, 264), "large candidate refused");
    CHECK(!RdcubDiskPath(0, 0, 264), "no output");
    CHECK(!RdcubDiskPath(0, path, 0), "zero capacity");
    CHECK(!RdcubDiskPath(0, path, 28), "terminator needs room");
    CHECK(RdcubDiskPath(0, path, 29) && path[28] == 0, "exact capacity");
    CHECK(!RdcubDiskPath(1, path, 28), "second path needs terminator");
    CHECK(RdcubDiskPath(1, path, 29) && path[28] == 0, "second exact capacity");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    diskScan();
    diskLoad();
    resources();
    keys();
    decisions();
    ownImage();
    printf("test_ntboot: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
