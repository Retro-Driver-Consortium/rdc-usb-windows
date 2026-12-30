/*
 * rdcu_sfr.h - the start-failure record, RdcUsbStartFailure: a REG_BINARY
 * that rdcuxhci.sys and rdcuehci.sys write in a controller's driver key
 * when its start fails, and that the USB Tree reads, so the reason of a
 * Code 10 can be read after Windows removed the driver's device, or after
 * a restart (design record 0261). Shared byte for byte by the drivers, the
 * USB Tree and the host tests, so it uses no DDK or Windows type:
 * constants and byte macros only.
 *
 * Every field is a little-endian 32-bit unsigned value at a fixed offset,
 * then a short ASCII text; a reader takes bytes, never a structure
 * overlay. A layout change is a new RDCU_SFR_VERSION; a reader takes a
 * longer record with a nonzero version and a declared length from 96
 * through the value's length. Version 2 keeps all version 1 offsets, so
 * the 0.1.8.0 Tree reads its original fields. New readers read version 1
 * and use the version 2 blocks when the declared length and flags cover
 * them. The earlier 172-byte version 2 layout never shipped.
 *
 * The record is overwritten at each failed start. A start that succeeds,
 * where a failure record is there, writes the record again with the step
 * RDCU_SFR_STEP_NONE (cleared), so a machine whose controllers never
 * failed sees no write at all, and no value is ever deleted (Windows 98's
 * NTKERN exports no ZwDeleteValueKey).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#ifndef RDCU_SFR_H
#define RDCU_SFR_H

/* The value's name, RdcUsbStartFailure, is spelt where each driver writes
 * it and where the USB Tree reads it, so the settings check finds each. */

#define RDCU_SFR_MAGIC          0x52465352UL    /* 'RSFR' */
#define RDCU_SFR_VERSION        2UL

#define RDCU_SFR_O_MAGIC        0UL
#define RDCU_SFR_O_VERSION      4UL
#define RDCU_SFR_O_BYTES        8UL     /* the record's own length        */
#define RDCU_SFR_O_DRIVER       12UL    /* RDCU_SFR_DRV_*                 */
#define RDCU_SFR_O_DRIVER_VER   16UL    /* XHCI_VER_PACKED (rdcu_verpk.h) */
#define RDCU_SFR_O_STEP         20UL    /* RDCU_SFR_STEP_*                */
#define RDCU_SFR_O_STATUS       24UL    /* the start's NTSTATUS           */
#define RDCU_SFR_O_DETAIL       28UL    /* the step's own code (below)    */
#define RDCU_SFR_O_DETAIL2      32UL    /* a second code (below)          */
#define RDCU_SFR_O_BAR_LOW      36UL    /* the register window, raw       */
#define RDCU_SFR_O_BAR_HIGH     40UL
#define RDCU_SFR_O_BAR_LENGTH   44UL
#define RDCU_SFR_O_INT_LEVEL    48UL    /* the raw interrupt's level/line,
                                           or with RDCU_SFR_F_MESSAGE the
                                           messages granted              */
#define RDCU_SFR_O_INT_VECTOR   52UL    /* the translated vector          */
#define RDCU_SFR_O_FLAGS        56UL    /* RDCU_SFR_F_*                   */
#define RDCU_SFR_O_ATTEMPT      60UL    /* this device object's failed
                                           starts in a row, from 1        */
#define RDCU_SFR_O_TEXT         64UL    /* ASCII, NUL-padded              */
#define RDCU_SFR_TEXT_BYTES     32UL
#define RDCU_SFR_V1_BYTES       96UL

/* Version 2's xHCI register snapshot and Supported Protocol evidence. */
#define RDCU_SFR_O_IDENTITY     96UL
#define RDCU_SFR_O_STEP_WORD   128UL
#define RDCU_SFR_O_WAITED_US   144UL
#define RDCU_SFR_O_INIT_VALID  148UL
#define RDCU_SFR_O_INIT_STEP   152UL
#define RDCU_SFR_INIT_END      156UL

#define RDCU_SFR_ID_CAP_DWORD0  0
#define RDCU_SFR_ID_HCSPARAMS1  1
#define RDCU_SFR_ID_HCSPARAMS2  2
#define RDCU_SFR_ID_HCSPARAMS3  3
#define RDCU_SFR_ID_HCCPARAMS1  4
#define RDCU_SFR_ID_HCCPARAMS2  5
#define RDCU_SFR_ID_DBOFF       6
#define RDCU_SFR_ID_RTSOFF      7
#define RDCU_SFR_ID_WORDS       8
#define RDCU_SFR_STEP_WORDS     4

#define RDCU_SFR_O_USB_COUNT    156UL
#define RDCU_SFR_O_MAP_STORED   160UL
#define RDCU_SFR_O_MAP_SKIPPED  164UL
#define RDCU_SFR_O_MAP_TRIMMED  168UL
#define RDCU_SFR_O_MAP_ENTRIES  172UL
#define RDCU_SFR_MAP_MAX        16UL
#define RDCU_SFR_MAP_ENTRY_BYTES 8UL
#define RDCU_SFR_V2_BYTES       (RDCU_SFR_O_MAP_ENTRIES + RDCU_SFR_MAP_ENTRY_BYTES * RDCU_SFR_MAP_MAX)
#define RDCU_SFR_BYTES          RDCU_SFR_V2_BYTES
#define RDCU_SFR_MAX_BYTES      512UL

typedef char RdcuSfrSizeCheck[(RDCU_SFR_BYTES <= RDCU_SFR_MAX_BYTES) ? 1 : -1];

#define RDCU_SFR_MAP_PACK(major, minor, offset, count) \
    ((((unsigned long)(major) & 0xFFUL) << 24) | \
     (((unsigned long)(minor) & 0xFFUL) << 16) | \
     (((unsigned long)(offset) & 0xFFUL) << 8) | ((unsigned long)(count) & 0xFFUL))
#define RDCU_SFR_MAP_MAJOR(word)  (((word) >> 24) & 0xFFUL)
#define RDCU_SFR_MAP_MINOR(word)  (((word) >> 16) & 0xFFUL)
#define RDCU_SFR_MAP_OFFSET(word) (((word) >> 8) & 0xFFUL)
#define RDCU_SFR_MAP_COUNT(word)  ((word) & 0xFFUL)

#define RDCU_SFR_MAP_DETAIL_PACK(psic, slot, outcome) \
    (((psic) & 0xFUL) | (((slot) & 0x1FUL) << 4) | (((outcome) & 0xFUL) << 9))
#define RDCU_SFR_MAP_DETAIL_PSIC(word)       ((word) & 0xFUL)
#define RDCU_SFR_MAP_DETAIL_SLOT_TYPE(word)  (((word) >> 4) & 0x1FUL)
#define RDCU_SFR_MAP_DETAIL_OUTCOME(word)    (((word) >> 9) & 0xFUL)

#define RDCU_SFR_MAP_DETAIL_KEPT             1
#define RDCU_SFR_MAP_DETAIL_CLAMPED          2
#define RDCU_SFR_MAP_DETAIL_TRIMMED          3
#define RDCU_SFR_MAP_DETAIL_PSI_TRUNCATED    4
#define RDCU_SFR_MAP_DETAIL_PAST_LIMIT       5
#define RDCU_SFR_MAP_DETAIL_SKIPPED          6
#define RDCU_SFR_MAP_DETAIL_NO_RANGE         7
#define RDCU_SFR_MAP_DETAIL_REFUSED          8

/* Which driver wrote it. */
#define RDCU_SFR_DRV_XHCI       1UL
#define RDCU_SFR_DRV_EHCI       2UL

/*
 * The step that failed. DETAIL and DETAIL2 by step:
 *   REFUSED      DETAIL the coexistence verdict (rdcu_coex.h), or
 *                0xFFFFFFFF for a start of a controller already started
 *   CONTROLLER,
 *   HANDOFF,
 *   HALT_RESET,
 *   CAPS         rdcuxhci: DETAIL the core's InitStep (XHCI_INIT_STEP_*),
 *                DETAIL2 its InitStatus; rdcuehci: DETAIL the driver's
 *                start answer
 *   RES_NO_MEMORY rdcuehci: DETAIL its window pick (RDCU_EHCI_PICK_*)
 *   WINDOW       rdcuehci: DETAIL the value refused there
 *   MAP          xHCI DETAIL RDCU_SFR_AT_BAR_HIGH for an unreachable BAR
 *   OTHER        DETAIL where (RDCU_SFR_AT_*); for BRIDGE, DETAIL2 has
 *                the packed BDF in 31:16 and PCI Command in 15:0
 */
#define RDCU_SFR_STEP_NONE          0UL   /* cleared: the last start ran  */
#define RDCU_SFR_STEP_LOWER         1UL   /* the bus driver below refused */
#define RDCU_SFR_STEP_REFUSED       2UL   /* refused before the resources */
#define RDCU_SFR_STEP_RES_NONE      3UL   /* no resources were granted    */
#define RDCU_SFR_STEP_RES_NO_MEMORY 4UL   /* no usable register window    */
#define RDCU_SFR_STEP_RES_NO_INT    5UL   /* no interrupt, and no polling */
#define RDCU_SFR_STEP_DELIVERY      6UL   /* the interrupt delivery
                                             refused (settings)           */
#define RDCU_SFR_STEP_MAP           7UL   /* the registers not mapped     */
#define RDCU_SFR_STEP_DMA           8UL   /* DMA adapter or memory        */
#define RDCU_SFR_STEP_CONNECT       9UL   /* the interrupt not connected  */
#define RDCU_SFR_STEP_HANDOFF       10UL  /* the BIOS hand-off            */
#define RDCU_SFR_STEP_HALT_RESET    11UL  /* the controller's halt/reset  */
#define RDCU_SFR_STEP_CAPS          12UL  /* capability or version refused */
#define RDCU_SFR_STEP_CONTROLLER    13UL  /* another step of the
                                             controller's initialisation  */
#define RDCU_SFR_STEP_OTHER         14UL
#define RDCU_SFR_STEP_WINDOW        15UL  /* other registers, or RAM, at the
                                             address Windows gave         */
#define RDCU_SFR_STEP_LAST          15UL

/* Host refusal details. */
#define RDCU_SFR_AT_UNKNOWN         0UL
#define RDCU_SFR_AT_THREAD          1UL   /* the controller's thread      */
#define RDCU_SFR_AT_NOOP            2UL   /* interrupt mode 4's No Op     */
#define RDCU_SFR_AT_TEST            3UL   /* the test build's own refusal */
#define RDCU_SFR_AT_SLOTS           4UL   /* more controllers than served */
#define RDCU_SFR_AT_BUSY            5UL   /* the driver's lock not had    */
#define RDCU_SFR_AT_PCI             6UL   /* the PCI function not found   */
#define RDCU_SFR_AT_STATE           7UL   /* no memory for its state      */
#define RDCU_SFR_AT_BAR_HIGH        8UL   /* MAP: BAR above VMM's reach   */
#define RDCU_SFR_AT_BRIDGE          9UL   /* OTHER: upstream PCI Command  */

/* RDCU_SFR_O_FLAGS. */
#define RDCU_SFR_F_MEMORY       0x00000001UL    /* a register window given */
#define RDCU_SFR_F_INTERRUPT    0x00000002UL    /* an interrupt given      */
#define RDCU_SFR_F_MESSAGE      0x00000004UL    /* ... message-signalled   */
#define RDCU_SFR_F_PORTS        0x00000008UL    /* the window is I/O ports */
#define RDCU_SFR_F_PORTMAP      0x00000010UL    /* port-map evidence given */
#define RDCU_SFR_F_INIT         0x00000020UL    /* init snapshot given  */
#define RDCU_SFR_F_TEST         0x80000000UL    /* written by a test build */

/* The core's InitStep values the steps are told by (rdc-usb-core's
 * xhci.h, XHCI_INIT_STEP_*), restated so the Tree needs no core header;
 * rdcu_hcd_ctl.c holds them to the core's at compile time. */
#define RDCU_SFR_INIT_CAP_SANITY    4UL
#define RDCU_SFR_INIT_CAP_DECODE    5UL
#define RDCU_SFR_INIT_PORT_MAP      6UL
#define RDCU_SFR_INIT_HANDOFF       7UL
#define RDCU_SFR_INIT_HALT          8UL
#define RDCU_SFR_INIT_RESET         9UL
#define RDCU_SFR_INIT_PORT_MAP_RECHECK 11UL

#define RDCU_SFR_INIT_RESOURCES            1UL
#define RDCU_SFR_INIT_INTERRUPT            2UL
#define RDCU_SFR_INIT_BUS_MASTER           3UL
#define RDCU_SFR_INIT_RECHECK              10UL
#define RDCU_SFR_INIT_PAGESIZE             12UL
#define RDCU_SFR_INIT_LAYOUT               13UL
#define RDCU_SFR_INIT_DCBAA                14UL
#define RDCU_SFR_INIT_COMMAND_RING         15UL
#define RDCU_SFR_INIT_EVENT_RING           16UL
#define RDCU_SFR_INIT_BUS_MASTER_RESTORE   17UL
#define RDCU_SFR_INIT_RUN                  18UL
#define RDCU_SFR_INIT_PORT_POWER           19UL
#define RDCU_SFR_INIT_ROOT_HUB             20UL
#define RDCU_SFR_INIT_NOOP                 21UL
#define RDCU_SFR_INIT_DONE                 22UL
#define RDCU_SFR_INIT_PSW                  23UL
#define RDCU_SFR_INIT_FAIL_INJECT          250UL

/* Core record 0112: valid bits and step word assignments. */
#define RDCU_SFR_VALID_CAP_DWORD0   0x0001UL
#define RDCU_SFR_VALID_HCSPARAMS1   0x0002UL
#define RDCU_SFR_VALID_HCSPARAMS2   0x0004UL
#define RDCU_SFR_VALID_HCSPARAMS3   0x0008UL
#define RDCU_SFR_VALID_HCCPARAMS1   0x0010UL
#define RDCU_SFR_VALID_HCCPARAMS2   0x0020UL
#define RDCU_SFR_VALID_DBOFF        0x0040UL
#define RDCU_SFR_VALID_RTSOFF       0x0080UL
#define RDCU_SFR_VALID_STEP_WORD(i) (0x0100UL << (i))
#define RDCU_SFR_VALID_WAITED_US    0x1000UL

/* HANDOFF: ownership before/after and SMI control/status before/after. */
#define RDCU_SFR_HANDOFF_LEGSUP_BEFORE  0
#define RDCU_SFR_HANDOFF_LEGSUP_AFTER   1
#define RDCU_SFR_HANDOFF_LEGCTL_BEFORE  2
#define RDCU_SFR_HANDOFF_LEGCTL_AFTER   3

/* HALT, RESET, RUN: last command/status reads and the last wait reached. */
#define RDCU_SFR_WAIT_USBCMD       0
#define RDCU_SFR_WAIT_USBSTS       1
#define RDCU_SFR_WAIT_CONDITION    2
#define RDCU_SFR_WAIT_HCH_SET      1
#define RDCU_SFR_WAIT_HCH_CLEAR    2
#define RDCU_SFR_WAIT_HCRST_CLEAR  3
#define RDCU_SFR_WAIT_CNR_CLEAR    4
#define RDCU_SFR_WAIT_FW_SETTLE    5

/* PAGESIZE, LAYOUT, DCBAA: page mask, scratchpads, flags and DMA bytes. */
#define RDCU_SFR_DMA_PAGESIZE      0
#define RDCU_SFR_DMA_SCRATCHPADS   1
#define RDCU_SFR_DMA_FLAGS         2
#define RDCU_SFR_DMA_COMMON_BYTES  3
#define RDCU_SFR_DMA_AC64          0x01UL
#define RDCU_SFR_DMA_SCRATCH_HIGH  0x02UL
#define RDCU_SFR_DMA_COMMON_HIGH   0x04UL
#define RDCU_SFR_DMA_SIZE_REFUSED  0x08UL

/* INTERRUPT, BUS_MASTER, BUS_MASTER_RESTORE: PCI config readings. */
#define RDCU_SFR_PCI_COMMAND      0
#define RDCU_SFR_PCI_INTERRUPT_PIN 1

/* NOOP: submit status, USBSTS, and ring index (bits 30:0), cycle (31). */
#define RDCU_SFR_NOOP_STATUS       0
#define RDCU_SFR_NOOP_USBSTS       1
#define RDCU_SFR_NOOP_COMMAND_RING 2
#define RDCU_SFR_NOOP_EVENT_RING   3
#define RDCU_SFR_RING_CYCLE_SHIFT  31

/* PORT_MAP, PORT_MAP_RECHECK: status of the parser and its group counts. */
#define RDCU_SFR_MAP_STATUS       0
#define RDCU_SFR_MAP_PROTOCOLS    1
#define RDCU_SFR_MAP_SKIPPED      2
#define RDCU_SFR_MAP_TRIMMED      3

/* The two port-map steps use the core's XHCI_CAPS_* codes in DETAIL2. */
#define RDCU_SFR_CAPS_NO_LIST                   2UL
#define RDCU_SFR_CAPS_OUT_OF_RANGE              3UL
#define RDCU_SFR_CAPS_LOOP                      4UL
#define RDCU_SFR_CAPS_TOO_MANY_PROTOCOLS        5UL
#define RDCU_SFR_CAPS_BAD_PORT_RANGE            6UL
#define RDCU_SFR_CAPS_OVERLAPPING_PORT          7UL
#define RDCU_SFR_CAPS_NO_MANAGED_PORTS          9UL
#define RDCU_SFR_CAPS_LEGACY_MOVED              10UL
#define RDCU_SFR_CAPS_TOPOLOGY_CHANGED          11UL
#define RDCU_SFR_CAPS_NOT_DECODING              12UL

/* rdcuehci's window checks (rdcu_ehci_pure.h, RDCU_EHCI_PICK_*), the
 * RES_NO_MEMORY step's DETAIL, restated for the Tree; rdcu_ehci_os.c holds
 * them to the driver's. */
#define RDCU_SFR_EHCI_PICK_NONE         1UL
#define RDCU_SFR_EHCI_PICK_HIGH         2UL
#define RDCU_SFR_EHCI_PICK_PORT_XLATE   3UL
#define RDCU_SFR_EHCI_PICK_PORT_RANGE   4UL

/* The step a refused rdcuxhci controller start is told as, from the
 * core's InitStep. */
#define RDCU_SFR_STEP_OF_INIT(s)                                          \
    ((s) == RDCU_SFR_INIT_HANDOFF ? RDCU_SFR_STEP_HANDOFF                 \
     : ((s) == RDCU_SFR_INIT_HALT || (s) == RDCU_SFR_INIT_RESET)          \
         ? RDCU_SFR_STEP_HALT_RESET                                       \
     : ((s) == RDCU_SFR_INIT_CAP_SANITY || (s) == RDCU_SFR_INIT_CAP_DECODE) \
         ? RDCU_SFR_STEP_CAPS                                             \
         : RDCU_SFR_STEP_CONTROLLER)

/* A little-endian word into a byte buffer, and out of it. */
#define RDCU_SFR_PUT32(b, o, v)                                           \
    do {                                                                  \
        ((unsigned char *)(b))[(o)] = (unsigned char)((v) & 0xFFUL);      \
        ((unsigned char *)(b))[(o) + 1] =                                 \
            (unsigned char)(((v) >> 8) & 0xFFUL);                         \
        ((unsigned char *)(b))[(o) + 2] =                                 \
            (unsigned char)(((v) >> 16) & 0xFFUL);                        \
        ((unsigned char *)(b))[(o) + 3] =                                 \
            (unsigned char)(((v) >> 24) & 0xFFUL);                        \
    } while (0)
#define RDCU_SFR_GET32(b, o)                                              \
    ((unsigned long)((const unsigned char *)(b))[(o)] |                   \
     ((unsigned long)((const unsigned char *)(b))[(o) + 1] << 8) |        \
     ((unsigned long)((const unsigned char *)(b))[(o) + 2] << 16) |       \
     ((unsigned long)((const unsigned char *)(b))[(o) + 3] << 24))

/* The step's short name, as the record's text carries it and the Tree
 * shows it for a step it does not know by number. */
#define RDCU_SFR_STEP_TEXT(s)                                             \
    ((s) == RDCU_SFR_STEP_NONE          ? "cleared"                       \
     : (s) == RDCU_SFR_STEP_LOWER       ? "bus driver refused the start"  \
     : (s) == RDCU_SFR_STEP_REFUSED     ? "start refused"                 \
     : (s) == RDCU_SFR_STEP_RES_NONE    ? "no resources"                  \
     : (s) == RDCU_SFR_STEP_RES_NO_MEMORY ? "no register window"          \
     : (s) == RDCU_SFR_STEP_RES_NO_INT  ? "no interrupt"                  \
     : (s) == RDCU_SFR_STEP_DELIVERY    ? "interrupt delivery refused"    \
     : (s) == RDCU_SFR_STEP_MAP         ? "registers not mapped"          \
     : (s) == RDCU_SFR_STEP_DMA         ? "no DMA memory"                 \
     : (s) == RDCU_SFR_STEP_CONNECT     ? "interrupt not connected"       \
     : (s) == RDCU_SFR_STEP_HANDOFF     ? "BIOS hand-off"                 \
     : (s) == RDCU_SFR_STEP_HALT_RESET  ? "halt or reset"                 \
     : (s) == RDCU_SFR_STEP_CAPS        ? "capabilities or version"       \
     : (s) == RDCU_SFR_STEP_CONTROLLER  ? "controller initialisation"     \
     : (s) == RDCU_SFR_STEP_WINDOW      ? "not the controller's registers" \
                                        : "other")

/*
 * The builder, for the two drivers and the host tests alone: a unit that
 * defines RDCU_SFR_BUILDER before it includes this header gets it (and
 * uses it), so no other unit carries an unused static function. No C
 * runtime call: it builds in the kernel images as it does on the host.
 */
#if defined(RDCU_SFR_BUILDER)
typedef struct _RDCU_SFR_IN {
    unsigned long Driver;           /* RDCU_SFR_DRV_*                      */
    unsigned long DriverVersion;
    unsigned long Step;             /* RDCU_SFR_STEP_*                     */
    unsigned long Status;
    unsigned long Detail;
    unsigned long Detail2;
    unsigned long BarLow;
    unsigned long BarHigh;
    unsigned long BarLength;
    unsigned long IntLevel;
    unsigned long IntVector;
    unsigned long Flags;            /* RDCU_SFR_F_*                        */
    unsigned long Attempt;
    unsigned long InitIdentity[RDCU_SFR_ID_WORDS];
    unsigned long InitWord[RDCU_SFR_STEP_WORDS];
    unsigned long WaitedUs;
    unsigned long InitValid;
    unsigned long InitStep;
    unsigned long UsbCapabilityCount;
    unsigned long SkippedProtocolCount;
    unsigned long TrimmedProtocolCount;
    unsigned long UsbCapabilityEvidence[RDCU_SFR_MAP_MAX];
    unsigned long UsbCapabilityDetail[RDCU_SFR_MAP_MAX];
} RDCU_SFR_IN;

/* The record into b, RDCU_SFR_BYTES long; its text the step's name.
 * IRQL: any (it touches only its two arguments); takes no lock and needs
 * none held. */
static void RdcuSfrBuild(unsigned char *b, const RDCU_SFR_IN *in)
{
    const char *text;
    unsigned long i;
    unsigned long stored;
    unsigned long offset;

    for (i = 0; i < RDCU_SFR_BYTES; i++) {
        b[i] = 0;
    }
    RDCU_SFR_PUT32(b, RDCU_SFR_O_MAGIC, RDCU_SFR_MAGIC);
    RDCU_SFR_PUT32(b, RDCU_SFR_O_VERSION, RDCU_SFR_VERSION);
    RDCU_SFR_PUT32(b, RDCU_SFR_O_BYTES, RDCU_SFR_BYTES);
    RDCU_SFR_PUT32(b, RDCU_SFR_O_DRIVER, in->Driver);
    RDCU_SFR_PUT32(b, RDCU_SFR_O_DRIVER_VER, in->DriverVersion);
    RDCU_SFR_PUT32(b, RDCU_SFR_O_STEP, in->Step);
    RDCU_SFR_PUT32(b, RDCU_SFR_O_STATUS, in->Status);
    RDCU_SFR_PUT32(b, RDCU_SFR_O_DETAIL, in->Detail);
    RDCU_SFR_PUT32(b, RDCU_SFR_O_DETAIL2, in->Detail2);
    RDCU_SFR_PUT32(b, RDCU_SFR_O_BAR_LOW, in->BarLow);
    RDCU_SFR_PUT32(b, RDCU_SFR_O_BAR_HIGH, in->BarHigh);
    RDCU_SFR_PUT32(b, RDCU_SFR_O_BAR_LENGTH, in->BarLength);
    RDCU_SFR_PUT32(b, RDCU_SFR_O_INT_LEVEL, in->IntLevel);
    RDCU_SFR_PUT32(b, RDCU_SFR_O_INT_VECTOR, in->IntVector);
    RDCU_SFR_PUT32(b, RDCU_SFR_O_FLAGS, in->Flags);
    RDCU_SFR_PUT32(b, RDCU_SFR_O_ATTEMPT, in->Attempt);
    text = RDCU_SFR_STEP_TEXT(in->Step);
    for (i = 0; i + 1 < RDCU_SFR_TEXT_BYTES && text[i] != '\0'; i++) {
        b[RDCU_SFR_O_TEXT + i] = (unsigned char)text[i];
    }
    if (in->Flags & RDCU_SFR_F_INIT) {
        for (i = 0; i < RDCU_SFR_ID_WORDS; i++) {
            RDCU_SFR_PUT32(b, RDCU_SFR_O_IDENTITY + 4 * i, in->InitIdentity[i]);
        }
        for (i = 0; i < RDCU_SFR_STEP_WORDS; i++) {
            RDCU_SFR_PUT32(b, RDCU_SFR_O_STEP_WORD + 4 * i, in->InitWord[i]);
        }
        RDCU_SFR_PUT32(b, RDCU_SFR_O_WAITED_US, in->WaitedUs);
        RDCU_SFR_PUT32(b, RDCU_SFR_O_INIT_VALID, in->InitValid);
        RDCU_SFR_PUT32(b, RDCU_SFR_O_INIT_STEP, in->InitStep);
    }
    if (in->Flags & RDCU_SFR_F_PORTMAP) {
        stored = in->UsbCapabilityCount < RDCU_SFR_MAP_MAX
                     ? in->UsbCapabilityCount : RDCU_SFR_MAP_MAX;
        RDCU_SFR_PUT32(b, RDCU_SFR_O_USB_COUNT, in->UsbCapabilityCount);
        RDCU_SFR_PUT32(b, RDCU_SFR_O_MAP_STORED, stored);
        RDCU_SFR_PUT32(b, RDCU_SFR_O_MAP_SKIPPED, in->SkippedProtocolCount);
        RDCU_SFR_PUT32(b, RDCU_SFR_O_MAP_TRIMMED, in->TrimmedProtocolCount);
        for (i = 0; i < stored; i++) {
            offset = RDCU_SFR_O_MAP_ENTRIES + RDCU_SFR_MAP_ENTRY_BYTES * i;
            RDCU_SFR_PUT32(b, offset, in->UsbCapabilityEvidence[i]);
            RDCU_SFR_PUT32(b, offset + 4, in->UsbCapabilityDetail[i]);
        }
    }
}

/* For a value that is there: 1 when it is anything but this layout's
 * cleared record, so a successful start writes the cleared record over
 * it; 0 when it already is that record. b holds the value's first
 * `copied` bytes (RDCU_SFR_O_STEP + 4 being enough), `total` is the
 * value's whole length and `binary` whether it is a REG_BINARY. Cleared
 * means: a REG_BINARY with the magic, version 1 or 2, a length word
 * from that version's size to `total`, and step 0;
 * anything else (a failure record, an empty or short value, another type,
 * magic, version or length) is written over. IRQL: any (it touches only
 * its arguments); takes no lock and needs none held. */
static int RdcuSfrNeedsClear(const unsigned char *b, unsigned long copied,
                             unsigned long total, int binary)
{
    unsigned long version;
    unsigned long length;

    if (!binary || total < RDCU_SFR_V1_BYTES || copied < RDCU_SFR_O_STEP + 4 ||
        RDCU_SFR_GET32(b, RDCU_SFR_O_MAGIC) != RDCU_SFR_MAGIC) {
        return 1;
    }
    version = RDCU_SFR_GET32(b, RDCU_SFR_O_VERSION);
    length = RDCU_SFR_GET32(b, RDCU_SFR_O_BYTES);
    return length > total ||
           (version != 1 && version != 2) ||
           length < (version == 1 ? RDCU_SFR_V1_BYTES : RDCU_SFR_V2_BYTES) ||
           RDCU_SFR_GET32(b, RDCU_SFR_O_STEP) != RDCU_SFR_STEP_NONE;
}
#endif /* RDCU_SFR_BUILDER */

#endif /* RDCU_SFR_H */
