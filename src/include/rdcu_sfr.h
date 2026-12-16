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
 * longer record of its own version, reading the fields it knows.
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
#define RDCU_SFR_VERSION        1UL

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
#define RDCU_SFR_BYTES          96UL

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
 *   OTHER        DETAIL where (RDCU_SFR_AT_*)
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
#define RDCU_SFR_STEP_LAST          14UL

/* RDCU_SFR_STEP_OTHER's DETAIL. */
#define RDCU_SFR_AT_UNKNOWN         0UL
#define RDCU_SFR_AT_THREAD          1UL   /* the controller's thread      */
#define RDCU_SFR_AT_NOOP            2UL   /* interrupt mode 4's No Op     */
#define RDCU_SFR_AT_TEST            3UL   /* the test build's own refusal */
#define RDCU_SFR_AT_SLOTS           4UL   /* more controllers than served */
#define RDCU_SFR_AT_BUSY            5UL   /* the driver's lock not had    */
#define RDCU_SFR_AT_PCI             6UL   /* the PCI function not found   */
#define RDCU_SFR_AT_STATE           7UL   /* no memory for its state      */

/* RDCU_SFR_O_FLAGS. */
#define RDCU_SFR_F_MEMORY       0x00000001UL    /* a register window given */
#define RDCU_SFR_F_INTERRUPT    0x00000002UL    /* an interrupt given      */
#define RDCU_SFR_F_MESSAGE      0x00000004UL    /* ... message-signalled   */
#define RDCU_SFR_F_PORTS        0x00000008UL    /* the window is I/O ports */
#define RDCU_SFR_F_TEST         0x80000000UL    /* written by a test build */

/* The core's InitStep values the steps are told by (rdc-usb-core's
 * xhci.h, XHCI_INIT_STEP_*), restated so the Tree needs no core header;
 * rdcu_hcd_ctl.c holds them to the core's at compile time. */
#define RDCU_SFR_INIT_CAP_SANITY    4UL
#define RDCU_SFR_INIT_CAP_DECODE    5UL
#define RDCU_SFR_INIT_HANDOFF       7UL
#define RDCU_SFR_INIT_HALT          8UL
#define RDCU_SFR_INIT_RESET         9UL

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
} RDCU_SFR_IN;

/* The record into b, RDCU_SFR_BYTES long; its text the step's name.
 * IRQL: any (it touches only its two arguments); takes no lock and needs
 * none held. */
static void RdcuSfrBuild(unsigned char *b, const RDCU_SFR_IN *in)
{
    const char *text;
    unsigned long i;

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
}

/* For a value that is there: 1 when it is anything but this layout's
 * cleared record, so a successful start writes the cleared record over
 * it; 0 when it already is that record. b holds the value's first
 * `copied` bytes (RDCU_SFR_O_STEP + 4 being enough), `total` is the
 * value's whole length and `binary` whether it is a REG_BINARY. Cleared
 * means: a REG_BINARY of at least RDCU_SFR_BYTES bytes with the magic,
 * version 1, a length word from RDCU_SFR_BYTES to `total`, and step 0;
 * anything else (a failure record, an empty or short value, another type,
 * magic, version or length) is written over. IRQL: any (it touches only
 * its arguments); takes no lock and needs none held. */
static int RdcuSfrNeedsClear(const unsigned char *b, unsigned long copied,
                             unsigned long total, int binary)
{
    if (!binary || total < RDCU_SFR_BYTES || copied < RDCU_SFR_O_STEP + 4 ||
        RDCU_SFR_GET32(b, RDCU_SFR_O_MAGIC) != RDCU_SFR_MAGIC ||
        RDCU_SFR_GET32(b, RDCU_SFR_O_VERSION) != RDCU_SFR_VERSION ||
        RDCU_SFR_GET32(b, RDCU_SFR_O_BYTES) < RDCU_SFR_BYTES ||
        RDCU_SFR_GET32(b, RDCU_SFR_O_BYTES) > total) {
        return 1;
    }
    return RDCU_SFR_GET32(b, RDCU_SFR_O_STEP) != RDCU_SFR_STEP_NONE;
}
#endif /* RDCU_SFR_BUILDER */

#endif /* RDCU_SFR_H */
