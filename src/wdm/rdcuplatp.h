/*
 * rdcuplatp.h - RdcuPlatInit (rdcuplat.h) called with the registry path
 * DriverEntry was given, as a counted string that may be absent: its text
 * and length when there is one, 0 and 0 when the loader gave none. So the
 * facts are read on every load: a 64-bit image is NT's whatever its path,
 * and an x86 image's selector is kept for the log with its answer unsure
 * (design record 0025, section 9.2).
 *
 * `path` is any pointer to a structure with the members Buffer and Length
 * of a UNICODE_STRING, or a null pointer. The macro evaluates `path` more
 * than once, so it is given a plain name, never an expression with a side
 * effect. The caller includes rdcuplat.h. IRQL and locks: as RdcuPlatInit's.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */
#ifndef RDCUPLATP_H
#define RDCUPLATP_H

#define RDCU_PLAT_INIT_PATH(path)                                        \
    RdcuPlatInit((path) != 0 ? (const unsigned short *)(path)->Buffer   \
                             : (const unsigned short *)0,               \
                 (path) != 0 ? (unsigned int)(path)->Length : 0U)

#endif
