/*
 * rdcuwioc.h - the requests of rdcuwdm.sys's control device, \Device\RdcUsbWdm
 * (\\.\RdcUsbWdm from user mode), the WDM shim below on Windows NT 3.1 to
 * 4.0 (docs/design/0013-nt-wdm-shim-below.md, sections 1 and 6). The shim
 * (src/ntwdm) was retired; this header stays with the test program
 * tests/ntwdm/rdcuwctl.c, whose shim commands now find no such device. It
 * needs no kit header.
 *
 * The plug and unplug requests are the test build's alone (the record,
 * section 6): the release build refuses them with STATUS_INVALID_DEVICE_REQUEST.
 *
 * Copyright (c) 2026 Retro Driver Consortium
 */

#ifndef RDCUWIOC_H
#define RDCUWIOC_H

#define RDCUW_DOS_NAME_A "\\\\.\\RdcUsbWdm"

/* CTL_CODE(FILE_DEVICE_UNKNOWN, function, METHOD_BUFFERED, FILE_ANY_ACCESS). */
#define RDCUW_CTL(f) (0x00220000UL | ((unsigned long)(f) << 2))

/* Output: the shim's text log, ASCII lines ending in CR LF, as far as the
   buffer holds. */
#define IOCTL_RDCUW_GET_LOG  RDCUW_CTL(0xA00)
/* Output: RDCUW_STATE. */
#define IOCTL_RDCUW_STATE    RDCUW_CTL(0xA01)
/* Test build. Input: RDCUW_PLUG_IN; output: RDCUW_RESULT, Number the test
   device's number. */
#define IOCTL_RDCUW_PLUG     RDCUW_CTL(0xA02)
/* Test build. Input: RDCUW_UNPLUG_IN; output: RDCUW_RESULT, Number 1 when
   the device was removed, 0 when it stays. */
#define IOCTL_RDCUW_UNPLUG   RDCUW_CTL(0xA03)

/* A test device's identifiers: ASCII, its hardware identifiers each ended
   by a NUL and the list by a second NUL, then its compatible identifiers
   the same way. At most RDCUW_IDS_MAX bytes. */
#define RDCUW_IDS_MAX 512

typedef struct RDCUW_PLUG_IN {
    unsigned long Flags;            /* none defined; 0 */
    char Ids[RDCUW_IDS_MAX];
} RDCUW_PLUG_IN;

/* Unplug flags. */
#define RDCUW_UNPLUG_ORDERLY 1      /* query first, as a safe removal */

typedef struct RDCUW_UNPLUG_IN {
    unsigned long Number;
    unsigned long Flags;
} RDCUW_UNPLUG_IN;

typedef struct RDCUW_RESULT {
    long Status;                    /* NTSTATUS of the step */
    unsigned long Number;
} RDCUW_RESULT;

typedef struct RDCUW_STATE {
    unsigned long Size;             /* sizeof(RDCUW_STATE) */
    unsigned long PoolBytes;        /* the shim's own pool, in use */
    unsigned long PoolBlocks;
    unsigned long Drivers;          /* hosted drivers loaded */
    unsigned long Devices;          /* devices present */
    unsigned long PnpSent;          /* Plug and Play requests sent */
    unsigned long PowerSent;        /* power requests sent */
    unsigned long Refused;          /* loads refused */
    unsigned long TestBuild;        /* 1 in the test build */
} RDCUW_STATE;

#endif
