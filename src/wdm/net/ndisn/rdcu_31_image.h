/* Interfaces for locating and relocating the loaded PE32 image.
 * Adapted from rdc-winwdm src/ndis/wknimage.h, commit 905ac1928.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU31_IMAGE_H
#define RDCU31_IMAGE_H

#define RDCU31_IMAGE_PAGE 0x1000UL
#define RDCU31_IMAGE_SCAN 256UL             /* pages looked back for the headers: 1 MB */

/* SizeOfImage of the PE32 image whose headers start at base, or 0 when
 * base does not start one. */
unsigned long Rdcu31ImageSize(const unsigned char *base);

/* The image that holds inside: the nearest page at or below it that starts
 * a PE32 image whose size reaches past inside, or 0. Reads only pages from
 * that one up to inside's, which lie in the image. */
const unsigned char *Rdcu31ImageBase(const unsigned char *inside);

/* Applies image's base relocations to its copy, which was made of the image
 * as loaded and now lies delta bytes from it: each HIGHLOW site moved by
 * delta, ABSOLUTE entries skipped. Nonzero on success; 0 for another type
 * or a block outside the image, the copy then not to be run. */
int Rdcu31ImageRelocate(unsigned char *image, unsigned long size, unsigned long delta);

#endif
