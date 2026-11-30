/*
 * rdcubtp.c - the pure part of rdcuboot.sys (design record 0068; rdcubtp.h
 * says what each routine answers). Every routine here is a plain function
 * of its arguments; each says its IRQL and that it takes no lock.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcubtp.h"

/* IRQL: any at which the memory given may be read; pure, no lock. */
static unsigned long u16(const unsigned char *p) { return (unsigned long)p[0] | (unsigned long)p[1] << 8; }
/* IRQL: any at which the memory given may be read; pure, no lock. */
static unsigned long u32(const unsigned char *p) { return u16(p) | u16(p + 2) << 16; }

/* IRQL: any; pure, no lock. */
static int upper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }

/* IRQL: any; pure, no lock. */
static int nameChar(int c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
           c == '_' || c == '-' || c == '$' || c == '~';
}

/* IRQL: any at which the memory given may be read; pure, no lock. */
int RdcubResName(const char *file, char *out, unsigned long capacity)
{
    unsigned long i, stem = 0, ext = 0;
    int dot = 0;
    if (!file || !out || capacity < 9) return 0;
    for (i = 0; file[i]; ++i) {
        if (file[i] == '.') {
            if (dot || !stem) return 0;
            dot = 1;
        } else if (!nameChar((unsigned char)file[i])) return 0;
        else if (dot) ++ext;
        else if (++stem > 8) return 0;
        else out[stem - 1] = (char)upper((unsigned char)file[i]);
    }
    if (!stem || ext > 3 || (dot && !ext)) return 0;
    out[stem] = 0;
    return 1;
}

/* IRQL: any; pure, no lock. */
/* The range [offset, offset + length) lies inside size bytes. */
static int inside(unsigned long offset, unsigned long length, unsigned long size)
{
    return offset <= size && length <= size - offset;
}

/* IRQL: any at which the memory given may be read; pure, no lock. */
/* An entry of a resource directory at dir (an offset in the resource
 * section of resSize bytes at res) that matches by ID or by name: its
 * offset field, else 0xFFFFFFFF. */
static unsigned long entryFor(const unsigned char *res, unsigned long resSize, unsigned long dir, unsigned long id,
                              const char *name)
{
    unsigned long named, ids, i, n;
    if (!inside(dir, 16, resSize)) return 0xFFFFFFFFUL;
    named = u16(res + dir + 12);
    ids = u16(res + dir + 14);
    n = named + ids;
    if (!inside(dir + 16, n * 8, resSize)) return 0xFFFFFFFFUL;
    for (i = 0; i < n; ++i) {
        const unsigned char *e = res + dir + 16 + i * 8;
        unsigned long key = u32(e);
        if (name == 0) {
            if (!(key & 0x80000000UL) && key == id) return u32(e + 4);
        } else if (key & 0x80000000UL) {
            unsigned long at = key & 0x7FFFFFFFUL, len, k;
            if (!inside(at, 2, resSize)) continue;
            len = u16(res + at);
            if (!inside(at + 2, len * 2, resSize)) continue;
            for (k = 0; k < len && name[k]; ++k) {
                unsigned long c = u16(res + at + 2 + k * 2);
                if (c > 0x7F || upper((int)c) != upper((unsigned char)name[k])) break;
            }
            if (k == len && name[k] == 0) return u32(e + 4);
        }
    }
    return 0xFFFFFFFFUL;
}

/* IRQL: any at which the memory given may be read; pure, no lock. */
int RdcubResFind(const unsigned char *base, unsigned long imageSize, unsigned long type, const char *name,
                 const unsigned char **data, unsigned long *size)
{
    unsigned long pe, opt, dirs, resRva, resSize, at, dataRva, dataSize, level;
    const unsigned char *res;
    if (!base || !name || !data || !size || imageSize < 0x40) return 0;
    if (base[0] != 'M' || base[1] != 'Z') return 0;
    pe = u32(base + 0x3C);
    if (!inside(pe, 24 + 96, imageSize) || u32(base + pe) != 0x00004550UL) return 0;
    opt = pe + 24;
    if (u16(base + opt) != 0x10B) return 0;                  /* PE32 */
    dirs = u32(base + opt + 92);                            /* NumberOfRvaAndSizes */
    if (dirs < 3 || !inside(opt + 96, 3 * 8, imageSize)) return 0;
    resRva = u32(base + opt + 96 + 2 * 8);
    resSize = u32(base + opt + 96 + 2 * 8 + 4);
    if (!resRva || !resSize || !inside(resRva, resSize, imageSize)) return 0;
    res = base + resRva;
    /* Type by ID, then name, then the first language: three levels, each
     * a directory, then the data entry. */
    at = entryFor(res, resSize, 0, type, 0);
    for (level = 1; level < 3; ++level) {
        if (at == 0xFFFFFFFFUL || !(at & 0x80000000UL)) return 0;
        at &= 0x7FFFFFFFUL;
        if (level == 1) at = entryFor(res, resSize, at, 0, name);
        else {
            if (!inside(at, 16, resSize) || u16(res + at + 12) + u16(res + at + 14) == 0 ||
                !inside(at + 16, 8, resSize)) return 0;
            at = u32(res + at + 16 + 4);
        }
    }
    if (at == 0xFFFFFFFFUL || (at & 0x80000000UL) || !inside(at, 16, resSize)) return 0;
    dataRva = u32(res + at);
    dataSize = u32(res + at + 4);
    if (!dataSize || !inside(dataRva, dataSize, imageSize)) return 0;
    *data = base + dataRva;
    *size = dataSize;
    return 1;
}

/* IRQL: any at which the memory given may be read; pure, no lock. */
static int hexValue(const char *s, unsigned long n, unsigned long *out)
{
    unsigned long i, v = 0;
    if (!n || n > 8) return 0;
    for (i = 0; i < n; ++i) {
        int c = upper((unsigned char)s[i]);
        if (c >= '0' && c <= '9') v = v << 4 | (unsigned long)(c - '0');
        else if (c >= 'A' && c <= 'F') v = v << 4 | (unsigned long)(c - 'A' + 10);
        else return 0;
    }
    *out = v;
    return 1;
}

/* IRQL: any at which the memory given may be read; pure, no lock. */
int RdcubKeysNext(const char *text, unsigned long length, unsigned long *pos, RDCUB_KEYLINE *line)
{
    for (;;) {
        unsigned long start = *pos, end, p, nameEnd;
        if (!text || start >= length) return 0;
        for (end = start; end < length && text[end] != '\r' && text[end] != '\n'; ++end) ;
        p = end;
        while (p < length && (text[p] == '\r' || text[p] == '\n')) ++p;
        if (end == start || text[start] == ';') { *pos = p; continue; }
        if (end - start < 3 || text[start + 1] != ' ') return -1;
        line->Kind = 0;
        line->Dword = 0;
        if (text[start] == 'K') {
            line->Kind = RDCUB_KEY_KEY;
            line->Name = 0;
            line->NameLength = 0;
            line->Text = text + start + 2;
            line->TextLength = end - start - 2;
            *pos = p;
            return 1;
        }
        for (nameEnd = start + 2; nameEnd < end && text[nameEnd] != ' '; ++nameEnd) ;
        if (nameEnd == start + 2) return -1;
        line->Name = text + start + 2;
        line->NameLength = nameEnd - start - 2;
        if (line->NameLength == 1 && line->Name[0] == '@') line->NameLength = 0;
        line->Text = nameEnd < end ? text + nameEnd + 1 : text + end;
        line->TextLength = nameEnd < end ? end - nameEnd - 1 : 0;
        switch (text[start]) {
        case 'D':
            if (!hexValue(line->Text, line->TextLength, &line->Dword)) return -1;
            line->Kind = RDCUB_KEY_DWORD;
            break;
        case 'S': line->Kind = RDCUB_KEY_SZ; break;
        case 'X': line->Kind = RDCUB_KEY_EXPAND; break;
        case 'M': line->Kind = RDCUB_KEY_MULTI; break;
        case 'B':
            {
                unsigned long i, v;
                if (!line->TextLength || line->TextLength % 2) return -1;
                for (i = 0; i < line->TextLength; i += 2)
                    if (!hexValue(line->Text + i, 2, &v)) return -1;
            }
            line->Kind = RDCUB_KEY_BINARY;
            break;
        default: return -1;
        }
        *pos = p;
        return 1;
    }
}

/* IRQL: any at which the memory given may be read; pure, no lock. */
long RdcubKeyBytes(const RDCUB_KEYLINE *line, unsigned char *out, unsigned long capacity)
{
    unsigned long i, v;
    if (!line || !out || line->Kind != RDCUB_KEY_BINARY || line->TextLength / 2 > capacity) return -1;
    for (i = 0; i < line->TextLength / 2; ++i) {
        if (!hexValue(line->Text + i * 2, 2, &v)) return -1;
        out[i] = (unsigned char)v;
    }
    return (long)i;
}

/* IRQL: any; pure, no lock. */
int RdcubOrder(int hostDevice, int startKind)
{
    if (hostDevice) return RDCUB_HOST_ASK;
    return startKind == RDCUB_START_LATE ? RDCUB_HOST_LOAD : RDCUB_HOST_LATER;
}

/* IRQL: any; pure, no lock. */
static int MissingName(unsigned long status)
{
    return status == 0xC0000034UL || status == 0xC000003AUL;
}

/* IRQL: any; pure, no lock. */
int RdcubStartKind(unsigned long setupStatus, unsigned long directoryStatus,
                   unsigned long mapOpenStatus, unsigned long mapQueryStatus,
                   int *mapStatus)
{
    *mapStatus = RdcubKeyboardMapStatus(mapOpenStatus, mapQueryStatus);
    if (setupStatus == 0) return RDCUB_START_LATE;
    if (!MissingName(setupStatus)) return RDCUB_START_UNKNOWN;
    if ((directoryStatus & 0x80000000UL) == 0 || *mapStatus == RDCUB_KEYBOARD_PRESENT)
        return RDCUB_START_LATE;
    if (*mapStatus == RDCUB_KEYBOARD_ABSENT &&
        (MissingName(directoryStatus) || directoryStatus == 0xC000000FUL ||
         directoryStatus == 0xC000000EUL))
        return RDCUB_START_BOOT;
    return RDCUB_START_UNKNOWN;
}

/* IRQL: any; pure, no lock. */
int RdcubKeyboardMapStatus(unsigned long openStatus, unsigned long queryStatus)
{
    unsigned long status = openStatus == 0 ? queryStatus : openStatus;

    if (status == 0) return RDCUB_KEYBOARD_PRESENT;
    if (MissingName(status)) return RDCUB_KEYBOARD_ABSENT;
    return RDCUB_KEYBOARD_UNKNOWN;
}

/* IRQL: any; pure, no lock. */
int RdcubKeyboardLend(int startKind, int mapStatus)
{
    return startKind == RDCUB_START_LATE && mapStatus == RDCUB_KEYBOARD_PRESENT;
}

/* IRQL: any; pure, no lock. */
int RdcubDiskScan(int startKind, int hostDone, int refKnown, int typeKnown,
                   unsigned long entry, unsigned long base, unsigned long size)
{
    return startKind == RDCUB_START_LATE && hostDone && refKnown && typeKnown &&
           entry != 0 && base != 0 && size != 0 && size <= 0xFFFFFFFFUL - base &&
           entry >= base && entry - base < size;
}

/* IRQL: any; pure, no lock. */
int RdcubDiskLoad(int startKind, int hostDone, int refKnown, int typeKnown, int present)
{
    return startKind == RDCUB_START_LATE && hostDone && refKnown && typeKnown && !present;
}

/* Floppy order is fixed; the original DISK.SYS image may still be resident.
 * IRQL: buffers accessible; pure, no lock. */
int RdcubDiskPath(unsigned long candidate, unsigned short *out, unsigned long capacity)
{
    static const char *fixed[2] = { "\\Device\\Floppy0\\RDCUDISK.SYS", "\\Device\\Floppy1\\RDCUDISK.SYS" };
    unsigned long i;
    const char *text;
    if (!out || candidate >= 2) return 0;
    text = fixed[candidate];
    for (i = 0; text[i]; i++) {
        if (i + 1 >= capacity) return 0;
        out[i] = (unsigned short)text[i];
    }
    if (i >= capacity) return 0;
    out[i] = 0;
    return 1;
}

/* IRQL: any; pure, no lock. */
int RdcubKeysWanted(int startKind, int drivers, int pending)
{
    if (startKind == RDCUB_START_LATE) return 1;
    return startKind == RDCUB_START_BOOT && (drivers == 0 || pending == 1);
}

/* IRQL: any at which the memory given may be read; pure, no lock. */
int RdcubHostedPort(unsigned long deviceType, const unsigned short *driverName, unsigned long chars,
                    const char *service)
{
    static const char prefix[] = "\\DRIVER\\";
    unsigned long i, n = 0;
    if (deviceType != RDCUB_FILE_DEVICE_8042_PORT || !driverName || !service || !service[0]) return 0;
    for (i = 0; prefix[i]; ++i, ++n)
        if (n >= chars || driverName[n] > 0x7F || upper(driverName[n]) != prefix[i]) return 0;
    for (i = 0; service[i]; ++i, ++n)
        if (n >= chars || driverName[n] > 0x7F || upper(driverName[n]) != upper((unsigned char)service[i])) return 0;
    return n == chars;
}

/* IRQL: any; pure, no lock. */
int RdcubCmpWanted(int present, int isDword, unsigned long value)
{
    return !present || !isDword || value != 1;
}

/* IRQL: any at which the memory given may be read; pure, no lock. */
int RdcubHostBeside(const unsigned short *imagePath, unsigned long chars, unsigned short *out,
                    unsigned long capacity)
{
    static const char file[] = "WDMHOST.SYS";
    unsigned long i, cut = 0;
    if (!imagePath || !out) return 0;
    for (i = 0; i < chars && imagePath[i]; ++i) if (imagePath[i] == '\\') cut = i + 1;
    if (!cut || cut > capacity || sizeof(file) > capacity - cut) return 0;
    for (i = 0; i < cut; ++i) out[i] = imagePath[i];
    for (i = 0; file[i]; ++i) out[cut + i] = (unsigned short)file[i];
    out[cut + i] = 0;
    return 1;
}

/* IRQL: any at which the memory given may be read; pure, no lock. */
int RdcubHostKnowsProvider(const unsigned char *file, unsigned long size)
{
    static const char mark[] = "\\Device\\WdmHostImages";
    unsigned long n = sizeof(mark) - 1, i, k;
    if (!file || size < n * 2) return 0;
    for (i = 0; i <= size - n * 2; ++i) {
        for (k = 0; k < n; ++k)
            if (file[i + k * 2] != (unsigned char)mark[k] || file[i + k * 2 + 1] != 0) break;
        if (k == n) return 1;
    }
    return 0;
}

/* IRQL: any at which the memory given may be read; pure, no lock. */
int RdcubDriverImage(const unsigned char *file, unsigned long size)
{
    unsigned long pe, opt, optSize, sects, i, sec;
    if (!file || size < 0x40 || file[0] != 'M' || file[1] != 'Z') return 0;
    pe = u32(file + 0x3C);
    if (!inside(pe, 24, size) || u32(file + pe) != 0x00004550UL) return 0;
    if (u16(file + pe + 4) != 0x14C) return 0;              /* IMAGE_FILE_MACHINE_I386 */
    sects = u16(file + pe + 6);
    optSize = u16(file + pe + 20);
    opt = pe + 24;
    if (!sects || optSize < 96 || !inside(opt, optSize, size)) return 0;
    if (u16(file + opt) != 0x10B || u16(file + opt + 68) != 1) return 0;   /* PE32, native */
    sec = opt + optSize;
    if (!inside(sec, sects * 40, size)) return 0;
    for (i = 0; i < sects; ++i) {
        unsigned long raw = u32(file + sec + i * 40 + 20), rawSize = u32(file + sec + i * 40 + 16);
        if (rawSize && !inside(raw, rawSize, size)) return 0;
    }
    return 1;
}

/* Whether an image starts at `at` (its header read through `read`), and
 * its SizeOfImage. IRQL: that of `read`; pure, no lock. */
static int imageAt(unsigned long at, RDCUB_READ read, void *context, unsigned long *imageSize)
{
    unsigned char b[4];
    unsigned long e;
    if (!read(context, at, b, 2) || b[0] != 'M' || b[1] != 'Z') return 0;
    if (!read(context, at + 0x3C, b, 4)) return 0;
    e = u32(b);
    if (e >= 0x1000 - 4) return 0;
    if (!read(context, at + e, b, 4) || u32(b) != 0x00004550UL) return 0;
    /* SizeOfImage: 4 + 20 + 56 into the PE header (IMAGE_OPTIONAL_HEADER32). */
    if (!read(context, at + e + 0x50, b, 4)) return 0;
    *imageSize = u32(b);
    return 1;
}

/* IRQL: that of `read`; pure, no lock. */
unsigned long RdcubOwnBase(unsigned long driverStart, unsigned long here, unsigned long pages, RDCUB_READ read,
                           void *context, int *how)
{
    unsigned long p, i, size;
    if (driverStart != 0 && imageAt(driverStart, read, context, &size)) {
        *how = RDCUB_OWN_START;
        return driverStart;
    }
    p = here & ~0xFFFUL;
    for (i = 0; i < pages && p != 0; i++, p -= 0x1000UL) {
        unsigned char b;
        if (!read(context, p, &b, 1)) return 0;
        if (imageAt(p, read, context, &size) && here - p < size) {
            *how = RDCUB_OWN_WALK;
            return p;
        }
    }
    return 0;
}

/* IRQL: any; pure, no lock. */
int RdcubLateAsk(int startKind, unsigned long waitS, unsigned long halfSeconds, int files, int host)
{
    if (waitS > RDCUB_LATE_MAX_S) waitS = RDCUB_LATE_MAX_S;
    if (startKind != RDCUB_START_BOOT || halfSeconds >= waitS * 2) return 0;
    return files && host ? 1 : -1;
}
