/*
 * rdcubtp.h - the pure part of rdcuboot.sys, the boot piece of NT 3.1 to
 * 4.0's driver disk under rdc-winwdm (design record 0068): no system header
 * and no kernel call, so that the build host's suite (tests/host/
 * test_ntboot.c) runs every decision the piece takes. The piece's kernel
 * half calls these and does what they answer.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#ifndef RDCUBTP_H
#define RDCUBTP_H

/* rdc-winwdm's protocol (its design record 0035, its src/include/wk_boot.h),
 * restated as an interface: the provider's device, its request and record,
 * and the host's request to host what it has not. */
#define RDCUB_PROVIDER_NAME L"\\Device\\WdmHostImages"
#define RDCUB_IOCTL_IMAGE   0x0022242BUL  /* CTL_CODE(0x22, 0x90A, METHOD_NEITHER, FILE_ANY_ACCESS) */
#define RDCUB_IOCTL_HOST    0x0022242CUL  /* CTL_CODE(0x22, 0x90B, METHOD_BUFFERED, FILE_ANY_ACCESS) */
#define RDCUB_NAME_CHARS    32u

typedef struct RDCUB_IMAGE {
    char Name[RDCUB_NAME_CHARS];       /* in: the file's base name, terminated */
    void *Base;                        /* out */
    unsigned long Size;                /* out */
} RDCUB_IMAGE;

#define RDCUB_RT_RCDATA 10u

/* The resource name a file is carried under: its stem in upper case, at
 * most 8 characters of letters, digits and _ - $ ~, from a base name with
 * at most one dot and an extension of at most 3 ("rdcuxhci.sys" is
 * RDCUXHCI). 1 and the name in out (capacity at least 9), else 0. */
int RdcubResName(const char *file, char *out, unsigned long capacity);

/* The bytes of the resource of type `type` (an ID) and name `name` (upper
 * case ASCII, matched without case) in an image mapped at `base`,
 * `imageSize` bytes, its first language. Every offset is checked inside
 * the image. 1 with data and size, else 0. */
int RdcubResFind(const unsigned char *base, unsigned long imageSize, unsigned long type, const char *name,
                 const unsigned char **data, unsigned long *size);

/* The key list (record 0068, section 3.1, item 2), a text of lines:
 *   K <path>            the key the next values go to, relative to Services
 *   D <name> <hex>      REG_DWORD
 *   S <name> <text>     REG_SZ, the text to the line's end
 *   X <name> <text>     REG_EXPAND_SZ
 *   M <name> <a>|<b>    REG_MULTI_SZ, its strings split at |
 *   B <name> <hex>      REG_BINARY, two hexadecimal digits a byte
 * <name> @ is the key's default value. A line beginning ; is a comment. */
#define RDCUB_KEY_KEY    1
#define RDCUB_KEY_DWORD  2
#define RDCUB_KEY_SZ     3
#define RDCUB_KEY_EXPAND 4
#define RDCUB_KEY_MULTI  5
#define RDCUB_KEY_BINARY 6

typedef struct RDCUB_KEYLINE {
    int Kind;
    const char *Name;                  /* not terminated: NameLength */
    unsigned long NameLength;          /* 0 for the default value */
    const char *Text;                  /* the path, the text or the strings */
    unsigned long TextLength;
    unsigned long Dword;
} RDCUB_KEYLINE;

/* The next line of text[0..length) from *pos: 1 with *line, 0 at the end,
 * -1 for a line that is none of the forms (*pos then at that line). */
int RdcubKeysNext(const char *text, unsigned long length, unsigned long *pos, RDCUB_KEYLINE *line);

/* A B line's bytes from its text (checked by RdcubKeysNext): the count
 * written into out, or -1 where they do not fit in capacity. */
long RdcubKeyBytes(const RDCUB_KEYLINE *line, unsigned char *out, unsigned long capacity);

/* What the piece does about the host (record 0068, section 3.3). */
#define RDCUB_HOST_ASK   1   /* \Device\WdmHost is there: send the request */
#define RDCUB_HOST_LOAD  2   /* late start, no host: make its service where missing, load it, then ask */
#define RDCUB_HOST_LATER 3   /* boot or unknown start, no host yet: it starts later and takes the images itself */
int RdcubOrder(int hostDevice, int startKind);

/* Setupdd, the driver directory and the keyboard map identify a late
 * start (record 0068, section 4.1). Only OBJECT_NAME_NOT_FOUND and
 * OBJECT_PATH_NOT_FOUND allow fallback from Setupdd. Those statuses,
 * NO_SUCH_FILE and NO_SUCH_DEVICE denote an absent driver directory.
 * Boot requires all three signals to be absent. mapStatus receives
 * the map classification for lending. IRQL: any; pure, no lock. */
#define RDCUB_START_LATE    1
#define RDCUB_START_BOOT    2
#define RDCUB_START_UNKNOWN 3
int RdcubStartKind(unsigned long setupStatus, unsigned long directoryStatus,
                   unsigned long mapOpenStatus, unsigned long mapQueryStatus,
                   int *mapStatus);

/* The query status applies only after opening the DEVICEMAP key. */
#define RDCUB_KEYBOARD_PRESENT 1
#define RDCUB_KEYBOARD_ABSENT  2
#define RDCUB_KEYBOARD_UNKNOWN 3
int RdcubKeyboardMapStatus(unsigned long openStatus, unsigned long queryStatus);
/* Lend the connection only for a late start with the keyboard map present. */
int RdcubKeyboardLend(int startKind, int mapStatus);

/* The late disk-class rescan (record 0068, section 3.3, question 1932).
 * Both name-lookup exports must be known, the host step done, and the
 * nonzero entry inside a nonempty image without address wrap.
 * IRQL: any; pure, no lock. */
int RdcubDiskScan(int startKind, int hostDone, int refKnown, int typeKnown,
                   unsigned long entry, unsigned long base, unsigned long size);

/* One load only where the late host is done, lookup is available and
 * the disk driver is absent. IRQL: any; pure, no lock. */
int RdcubDiskLoad(int startKind, int hostDone, int refKnown, int typeKnown, int present);

/* The two floppy paths of question 1933, in order. Returns 1 with a
 * terminated path, else 0. IRQL: buffers accessible; pure, no lock. */
int RdcubDiskPath(unsigned long candidate, unsigned short *out, unsigned long capacity);

/* The extra boot request (record 0068, section 3.5): -1 keep polling,
 * 0 stop, 1 ask once. halfSeconds counts completed 500 ms delays. The
 * requested-delay budget is capped before multiplication; 0 disables it.
 * IRQL: any; pure, no lock. */
#define RDCUB_LATE_WAIT_S 300UL
#define RDCUB_LATE_MAX_S 3600UL
int RdcubLateAsk(int startKind, unsigned long waitS, unsigned long halfSeconds, int files, int host);

/* Whether the piece writes the key list (record 0068, section 3.1, item
 * 4, and question 1761): in a late start, always (each value only where
 * it is missing); at a boot start, where Services\WDMHOST\Drivers is
 * absent (drivers 0), the system's first start after Setup, whose
 * [Config.wdmhost] holds the wait values alone, or where an earlier boot
 * start's writing of the list did not end whole (pending 1: the piece's
 * RdcUsbBootKeysPending, set before the list is written and cleared once
 * every line of it is; the installer clears it when it writes its own
 * keys); never where the start's kind is not known, nor at a boot start
 * where the Drivers key is there or not known (drivers 1 or -1) and
 * nothing is pending. */
int RdcubKeysWanted(int startKind, int drivers, int pending);

/* Whether a device is the hosted keyboard port (record 0068, section 4.3):
 * FILE_DEVICE_8042_PORT and its driver object named \Driver\ and the HID
 * minidriver's service name, without case. */
#define RDCUB_FILE_DEVICE_8042_PORT 0x27UL
int RdcubHostedPort(unsigned long deviceType, const unsigned short *driverName, unsigned long chars,
                    const char *service);

/* Whether ConnectMultiplePorts is to be written (question 1698): where it
 * is absent, not a REG_DWORD, or not 1. */
int RdcubCmpWanted(int present, int isDword, unsigned long value);

/* WDMHOST.SYS beside the piece (record 0068, section 3.3): the folder of
 * the piece's own ImagePath (up to its last backslash) and WDMHOST.SYS,
 * terminated, in out. 1, else 0 (no folder, or no room). */
int RdcubHostBeside(const unsigned short *imagePath, unsigned long chars, unsigned short *out,
                    unsigned long capacity);

/* Whether a file's bytes carry rdc-winwdm's provider device name as
 * UTF-16, the mark of a WDMHOST.SYS with its record 0035's additions. */
int RdcubHostKnowsProvider(const unsigned char *file, unsigned long size);

/* Whether a file's bytes are a whole x86 PE32 kernel driver image: the MZ
 * header, its PE header inside the file, machine 0x14C, an optional header
 * of PE32 (0x10B) that its own size holds, subsystem native (1), at least
 * one section, and every section's raw data inside the file. A WDMHOST.SYS
 * candidate is taken only where this and RdcubHostKnowsProvider both hold
 * (record 0068, section 3.3: "a PE image with rdc-winwdm's provider device
 * name in it"). */
int RdcubDriverImage(const unsigned char *file, unsigned long size);

/* The piece's own image base (record 0068, section 3.1, item 1), the place
 * its resources are found from. DriverStart where it is the start of an
 * image; else, as at a boot start, where NT 3.51 and 4.0 leave DriverStart
 * 0 until DriverEntry has returned, the first page at or below `here` (an
 * address in the piece's own code) that starts an image whose SizeOfImage
 * reaches `here`, walking down at most `pages` pages and stopping at the
 * first page that does not read. An image starts with MZ, its e_lfanew
 * below 0xFFC, and a PE signature there. read copies bytes at an address
 * and says whether it could. The base, with *how RDCUB_OWN_START or
 * RDCUB_OWN_WALK, else 0. */
typedef int (*RDCUB_READ)(void *context, unsigned long address, void *out, unsigned long bytes);
#define RDCUB_OWN_START 1
#define RDCUB_OWN_WALK  2
unsigned long RdcubOwnBase(unsigned long driverStart, unsigned long here, unsigned long pages, RDCUB_READ read,
                           void *context, int *how);

#endif
