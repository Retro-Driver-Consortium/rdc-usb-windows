/* PE32 loaded-image relocation for the NT 3.1 MAC.
 * Adapted from rdc-winwdm src/ndis/wknimage.c, commit 905ac1928.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
/* PE/COFF Optional Header Data Directories and Base Relocation Table. */
#include <stddef.h>
#include "rdcu_31_image.h"

/* Any IRQL, no lock. */
static unsigned long u16(const unsigned char *p) { return (unsigned long)p[0] | ((unsigned long)p[1] << 8); }
/* Any IRQL, no lock. */
static unsigned long u32(const unsigned char *p) { return u16(p) | (u16(p + 2) << 16); }
/* Any IRQL, no lock. */
static void put32(unsigned char *p, unsigned long v)
{
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
}

/* PASSIVE_LEVEL, no lock. */
unsigned long Rdcu31ImageSize(const unsigned char *base)
{
    unsigned long pe;
    if (base[0] != 'M' || base[1] != 'Z') return 0;
    pe = u32(base + 0x3C);
    /* The headers within the first page, as the images of this build have them. */
    if (pe < 0x40 || pe > RDCU31_IMAGE_PAGE - 24 - 0x60 - 8 * 6) return 0;
    if (base[pe] != 'P' || base[pe + 1] != 'E' || base[pe + 2] || base[pe + 3]) return 0;
    if (u16(base + pe + 24) != 0x10B) return 0;                     /* PE32 */
    return u32(base + pe + 24 + 0x38);
}

/* PASSIVE_LEVEL, no lock. */
const unsigned char *Rdcu31ImageBase(const unsigned char *inside)
{
    unsigned long at = (unsigned long)(size_t)inside;
    const unsigned char *page = inside - (at & (RDCU31_IMAGE_PAGE - 1));
    unsigned long i;
    for (i = 0; i < RDCU31_IMAGE_SCAN; ++i, page -= RDCU31_IMAGE_PAGE) {
        unsigned long size = Rdcu31ImageSize(page);
        if (size && (unsigned long)(inside - page) < size) return page;
    }
    return 0;
}

/* PASSIVE_LEVEL, no lock. */
int Rdcu31ImageRelocate(unsigned char *image, unsigned long size, unsigned long delta)
{
    unsigned long pe, rva, length, mappedSize, done = 0;
    if (size < 0x40) return 0;
    pe = u32(image + 0x3C);
    if (pe > size || size - pe < 24 + 0x60 + 8 * 6) return 0;
    mappedSize = Rdcu31ImageSize(image);
    if (!mappedSize || mappedSize > size || mappedSize < pe + 24 + 0x60 + 8 * 6) return 0;
    size = mappedSize;
    if (u32(image + pe + 24 + 0x5C) < 6) return 0;                  /* NumberOfRvaAndSizes */
    rva = u32(image + pe + 24 + 0x60 + 8 * 5);
    length = u32(image + pe + 24 + 0x60 + 8 * 5 + 4);
    if (!length) return 0;
    if (rva > size || length > size - rva) return 0;
    while (length - done >= 8) {
        const unsigned char *block = image + rva + done;
        unsigned long page = u32(block), bytes = u32(block + 4), i;
        if (bytes < 8 || bytes > length - done || (bytes & 1)) return 0;
        for (i = 8; i + 2 <= bytes; i += 2) {
            unsigned long entry = u16(block + i), offset = entry & 0xFFF, site;
            switch (entry >> 12) {
            case 0:                                                  /* IMAGE_REL_BASED_ABSOLUTE */
                break;
            case 3:                                                  /* IMAGE_REL_BASED_HIGHLOW */
                if (page > size - 4 || offset > size - 4 - page) return 0;
                site = page + offset;
                put32(image + site, (u32(image + site) + delta) & 0xFFFFFFFFUL);
                break;
            default:
                return 0;
            }
        }
        done += bytes;
    }
    return done == length;
}
