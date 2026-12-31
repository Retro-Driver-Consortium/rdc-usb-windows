/*
 * rdcu_ehci_pure.c - the kernel-free parts of rdcuehci.sys's seam host
 * (rdcu_ehci_pure.h). Written new for design record 0015, section 3.3.
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 */

#include "rdcu_ehci_pure.h"

/* OpenHCI 1.0a, section 7.1.1: revision 10h, optional Legacy bit 8.
   IRQL: any; no lock required. */
int RdcuEhciOhciRevisionOk(RDCU_EHCI_U32 Revision)
{
    return (Revision & ~0x100UL) == 0x10UL;
}

/* OpenHCI 1.0a, section 7.4.1: NDP is bits 7:0, at most 15.
   IRQL: any; no lock required. */
int RdcuEhciOhciPortsOk(RDCU_EHCI_U32 RhDescriptorA)
{
    RDCU_EHCI_U32 ports = RhDescriptorA & 0xFFUL;

    return ports >= 1 && ports <= 15;
}

/* EHCI 1.0, sections 2.2.1 and 2.2.2: CAPLENGTH at 00h, a reserved byte
   at 01h, HCIVERSION at 02h. The operational registers are dwords, so
   CAPLENGTH is a multiple of four. IRQL: any; no lock required. */
int RdcuEhciCapsOk(RDCU_EHCI_U32 CapHeader)
{
    RDCU_EHCI_U32 length = CapHeader & 0xFFUL;
    RDCU_EHCI_U32 version = CapHeader >> 16;

    return length >= 0x0CUL && (length & 3UL) == 0 &&
           (CapHeader & 0xFF00UL) == 0 && version != 0 &&
           version <= 0x01FFUL;
}

/* EHCI 1.0, section 2.2.3: N_PORTS (3:0) is 1 to 15, and bits 6:5 and
   19:17 are reserved. Bits 31:24 are reserved too, but controllers with
   an embedded transaction translator report it there, so they are not
   judged. IRQL: any; no lock required. */
int RdcuEhciHcsParamsOk(RDCU_EHCI_U32 HcsParams)
{
    return (HcsParams & 0x0FUL) != 0 && (HcsParams & 0x000E0060UL) == 0;
}

/* The capability registers, then the operational registers whose
   values tell (EHCI 1.0, sections 2.3.2, 2.3.4 and 2.3.8). It only
   reads, and refuses whatever USBSTS says of a halt: a range that is not
   the controller's can show HCHalted set. The PCI function's memory
   decode is not turned off to compare: firmware or a debug port may be
   using the registers (issue 0122). IRQL and locking follow Read. */
static int EhciWindowOk(void *Window, RDCU_EHCI_U32 Length, RDCU_EHCI_READ32 Read,
                        RDCU_EHCI_U32 *Report)
{
    RDCU_EHCI_U32 caps[3];
    RDCU_EHCI_U32 op, i;

    for (i = 0; i < 3; i++) {
        /* HCCPARAMS ends at 0Ch. */
        if (Length < 4 * i + sizeof(RDCU_EHCI_U32)) {
            *Report = 0;
            return 0;
        }
        caps[i] = *Report = Read(Window, 4 * i);
        if ((i == 0 && !RdcuEhciCapsOk(caps[0])) ||
            (i == 1 && !RdcuEhciHcsParamsOk(caps[1])) ||
            caps[i] == 0xFFFFFFFFUL) {
            return 0;
        }
    }
    op = caps[0] & 0xFFUL;
    /* PORTSC(n) is at 40h + 4n from the operational registers. */
    if (Length < op + 0x44UL + 4UL * (caps[1] & 0x0FUL)) {
        *Report = 0;
        return 0;
    }
    *Report = Read(Window, op + 0x04UL);        /* USBSTS */
    if (*Report == 0xFFFFFFFFUL) {
        return 0;
    }
    *Report = Read(Window, op + 0x0CUL);        /* FRINDEX, bits 13:0 */
    if ((*Report & ~0x3FFFUL) != 0) {
        return 0;
    }
    /* CONFIGFLAG: its reserved bits are not judged, as no system does. */
    *Report = Read(Window, op + 0x40UL);
    if (*Report == 0xFFFFFFFFUL) {
        return 0;
    }
    /* The capability registers are constant. */
    for (i = 0; i < 3; i++) {
        *Report = Read(Window, 4 * i);
        if (*Report != caps[i]) {
            return 0;
        }
    }
    return 1;
}

/* Record 0052, section 5.8. IRQL and locking follow Read. */
int RdcuEhciProbeWindow(RDCU_EHCI_U32 Type, RDCU_EHCI_U32 PciId, void *Window,
                       RDCU_EHCI_U32 Length, RDCU_EHCI_READ32 Read, RDCU_EHCI_U32 *Report)
{
    RDCU_EHCI_U32 descriptor, mask;
    unsigned attempt;

    if (Type != RDCU_EHCI_HC_OHCI) {
        /* One read that went wrong refuses no controller: the whole check
           again, as the OHCI's below. */
        for (attempt = 0; attempt < 4; attempt++) {
            if (EhciWindowOk(Window, Length, Read, Report)) {
                return 1;
            }
        }
        return 0;
    }
    *Report = 0;
    if (Length < sizeof(RDCU_EHCI_U32)) {
        return 0;
    }
    *Report = Read(Window, 0x00);
    if (!RdcuEhciOhciRevisionOk(*Report)) {
        return 0;
    }
    /* HcRhDescriptorA (OpenHCI 1.0a, section 7.4.1). */
    if (Length < 0x48UL + sizeof(RDCU_EHCI_U32)) {
        *Report = 0;
        return 0;
    }
    /* OpenHCI reserves bits 23:13. Linux OHCI read_roothub uses a
       different mask for the AMD-756 root-hub read erratum. */
    mask = PciId == 0x740C1022UL ? 0xFC0FE000UL : 0x00FFE000UL;
    for (attempt = 0; attempt < 5; attempt++) {
        descriptor = Read(Window, 0x48);
        *Report = 0x48000000UL | (descriptor & 0xFFUL);
        if ((descriptor & mask) == 0 && RdcuEhciOhciPortsOk(descriptor)) {
            return 1;
        }
    }
    return 0;
}

/* Windows 98 DDK inc/win98/VMM.H:3365; Windows 95 DDK INC32/VMM.H:3007. */
#define RDCU_EHCI_SYSSTATE_KERNEL32INITED 0x50000000UL

/* Leave the controller alone during the Win32 bootstrap (issue 0021,
   design record 0081). IRQL: any; no lock required. */
int RdcuEhciTakeOverWait(RDCU_EHCI_U32 Vmm, RDCU_EHCI_U32 InitState, RDCU_EHCI_U32 Hold)
{
    return Vmm != 0 && (Hold != 0 || InitState < RDCU_EHCI_SYSSTATE_KERNEL32INITED);
}
/* Bootstrap pacing, from the pending init decision or its published flag.
   IRQL: any; no lock required. */
RDCU_EHCI_U32 RdcuEhciQuietPace(int Pending, RDCU_EHCI_U32 NormalMs)
{
    return Pending ? 1000UL : NormalMs;
}

#include "rdculvl.h"
#include "xhci_xport.h"

/* IRQL: any; no lock held. */
int RdcuEhciIsOwned(RDCU_EHCI_U32 ClassReg, RDCU_EHCI_U32 Bar0,
                    const RDCU_EHCI_U32 *Owned, RDCU_EHCI_U32 Count)
{
    RDCU_EHCI_U32 base;
    RDCU_EHCI_U32 i;

    if ((ClassReg >> 8) != RDCU_EHCI_CLASS || (Bar0 & 1UL) != 0) {
        return 0;
    }
    base = Bar0 & ~0xFUL;
    if (base == 0) {
        return 0;
    }
    for (i = 0; i < Count; i++) {
        if (Owned[i] != 0 && Owned[i] == base) {
            return 1;
        }
    }
    return 0;
}

/* IRQL: any; no lock held. */
RDCU_EHCI_U32 RdcuEhciHiddenRead(RDCU_EHCI_U32 Off, int Size, int Present,
                                 RDCU_EHCI_U8 HdrType)
{
    RDCU_EHCI_U32 v = 0;
    int i;

    if (Size != 1 && Size != 2 && Size != 4) {
        Size = 4;
    }
    for (i = 0; i < Size; i++) {
        RDCU_EHCI_U32 at = Off + (RDCU_EHCI_U32)i;
        RDCU_EHCI_U32 b;

        if (!Present) {
            b = 0xFFUL;
        } else if (at < 4) {
            b = (RDCU_EHCI_ID_HIDDEN >> (8 * at)) & 0xFFUL;
        } else if (at == RDCU_EHCI_HDR_TYPE) {
            b = HdrType;
        } else {
            b = 0xFFUL;
        }
        v |= b << (8 * i);
    }
    return v;
}

/* IRQL: any; the caller serializes. */
RDCU_EHCI_U32 RdcuEhciOwnedAdd(RDCU_EHCI_OWNED *T, RDCU_EHCI_U32 Raw)
{
    return RdcuEhciOwnedAddKind(T, Raw, RDCU_WINDOW_MEMORY);
}

/* IRQL: any; the caller serializes. */
RDCU_EHCI_U32 RdcuEhciOwnedAddKind(RDCU_EHCI_OWNED *T, RDCU_EHCI_U32 Raw, RDCU_EHCI_U32 Kind)
{
    RDCU_EHCI_U32 i;

    if (Raw == 0 || (Kind != RDCU_WINDOW_MEMORY && Kind != RDCU_WINDOW_IO)) {
        return 0;
    }
    for (i = 0; i < RDCU_EHCI_OWNED_MAX; i++) {
        if (T->State[i] == RDCU_EHCI_ROW_FREE) {
            T->Raw[i] = Raw;
            T->Kind[i] = (RDCU_EHCI_U8)Kind;
            T->State[i] = RDCU_EHCI_ROW_OWNED;
            return i + 1;
        }
    }
    return 0;
}

/* IRQL: any; the caller serializes. */
void RdcuEhciOwnedLeave(RDCU_EHCI_OWNED *T, RDCU_EHCI_U32 Slot)
{
    if (Slot >= 1 && Slot <= RDCU_EHCI_OWNED_MAX && T->State[Slot - 1] == RDCU_EHCI_ROW_OWNED) {
        T->State[Slot - 1] = RDCU_EHCI_ROW_LEAVING;
    }
}

/* IRQL: any; the caller serializes. */
void RdcuEhciOwnedSweep(RDCU_EHCI_OWNED *T)
{
    RDCU_EHCI_U32 i;

    for (i = 0; i < RDCU_EHCI_OWNED_MAX; i++) {
        if (T->State[i] == RDCU_EHCI_ROW_LEAVING) {
            T->State[i] = RDCU_EHCI_ROW_FREE;
            T->Raw[i] = 0;
            T->Kind[i] = RDCU_WINDOW_NONE;
        }
    }
}

/* IRQL: any; the caller serializes. */
RDCU_EHCI_U32 RdcuEhciOwnedCount(const RDCU_EHCI_OWNED *T)
{
    RDCU_EHCI_U32 i;
    RDCU_EHCI_U32 n = 0;

    for (i = 0; i < RDCU_EHCI_OWNED_MAX; i++) {
        if (T->State[i] == RDCU_EHCI_ROW_OWNED) {
            n++;
        }
    }
    return n;
}

/* IRQL: any; the caller serializes. */
void RdcuEhciOwnedReachable(const RDCU_EHCI_OWNED *T, RDCU_EHCI_U32 *Out)
{
    RDCU_EHCI_U32 i;

    for (i = 0; i < RDCU_EHCI_OWNED_MAX; i++) {
        Out[i] = (T->State[i] == RDCU_EHCI_ROW_FREE) ? 0 : T->Raw[i];
    }
}

/* IRQL: any; the caller serializes. */
void RdcuEhciOwnedReachableKinds(const RDCU_EHCI_OWNED *T, RDCU_EHCI_U32 *Out,
                                 RDCU_EHCI_U8 *Kinds)
{
    RDCU_EHCI_U32 i;

    for (i = 0; i < RDCU_EHCI_OWNED_MAX; i++) {
        if (T->State[i] == RDCU_EHCI_ROW_FREE) {
            Out[i] = 0;
            Kinds[i] = RDCU_WINDOW_NONE;
        } else {
            Out[i] = T->Raw[i];
            Kinds[i] = T->Kind[i];
        }
    }
}

/* IRQL: as Read needs; no lock held by this function. */
RDCU_EHCI_U32 RdcuEhciSmbusRev(RDCU_EHCI_CFG_READ Read, void *Ctx, RDCU_EHCI_U32 MaxBus)
{
    RDCU_EHCI_U8 hdr[RDCU_EHCI_SMBUS_HDR_LEN];
    RDCU_EHCI_U32 bus, dev, fn;

    for (bus = 0; bus <= MaxBus && bus <= 0xFFUL; bus++) {
        for (dev = 0; dev < 32; dev++) {
            for (fn = 0; fn < 8; fn++) {
                RDCU_EHCI_U32 got = Read(Ctx, bus, dev, fn, hdr, sizeof(hdr));
                RDCU_EHCI_U32 id = 0xFFFFFFFFUL;

                if (got == 0 && dev == 0 && fn == 0) {
                    /* the HAL knows no such bus: on bus 0 the system
                       cannot tell; any other is passed over whole */
                    if (bus == 0) {
                        return RDCU_EHCI_SMBUS_UNKNOWN;
                    }
                    dev = 32;
                    break;
                }
                if (got >= 4) {
                    id = (RDCU_EHCI_U32)hdr[0] | ((RDCU_EHCI_U32)hdr[1] << 8) |
                         ((RDCU_EHCI_U32)hdr[2] << 16) | ((RDCU_EHCI_U32)hdr[3] << 24);
                    if ((id & 0xFFFFUL) == 0xFFFFUL) {
                        id = 0xFFFFFFFFUL;
                    }
                }
                if (id == RDCU_EHCI_SMBUS_ID) {
                    return (got > RDCU_EHCI_SMBUS_REV) ? (RDCU_EHCI_U32)hdr[RDCU_EHCI_SMBUS_REV]
                                                       : RDCU_EHCI_SMBUS_UNKNOWN;
                }
                /* the core's rule for a device's other functions
                   (hcehci.c, EhciSmbusRev), so that the function found is
                   the one its scan would find */
                if (fn == 0 && (id == 0xFFFFFFFFUL || id == 0 || got <= RDCU_EHCI_HDR_TYPE ||
                                (hdr[RDCU_EHCI_HDR_TYPE] & 0x80) == 0)) {
                    break;
                }
            }
        }
    }
    return 0;
}

/* The walk is RdcuEhciSmbusRev's, so that the function found is the one
   the core's own scan would reach first: the first function whose window
   is of kind Kind at Raw, of an EHCI's class alone where EhciOnly is set
   (RdcuEhciFindController), of any of the three types otherwise
   (RdcuEhciFindHc); Len bytes of each header read, a function read shorter
   not matched. IRQL: as Read needs; no lock held by this function. */
static int FindWalk(RDCU_EHCI_CFG_READ Read, void *Ctx, RDCU_EHCI_U32 MaxBus,
                    RDCU_EHCI_U32 Raw, RDCU_EHCI_U32 Kind, int EhciOnly, RDCU_EHCI_U32 Len,
                    RDCU_EHCI_U32 *Bus, RDCU_EHCI_U32 *Dev, RDCU_EHCI_U32 *Fn,
                    RDCU_EHCI_U32 *ClassReg)
{
    RDCU_EHCI_U8 hdr[RDCU_EHCI_FIND_HC_HDR_LEN];
    RDCU_EHCI_U8 kind = (RDCU_EHCI_U8)Kind;
    RDCU_EHCI_U32 bus, dev, fn;

    if (Raw == 0) {
        return 0;
    }
    for (bus = 0; bus <= MaxBus && bus <= 0xFFUL; bus++) {
        for (dev = 0; dev < 32; dev++) {
            for (fn = 0; fn < 8; fn++) {
                RDCU_EHCI_U32 got = Read(Ctx, bus, dev, fn, hdr, Len);
                RDCU_EHCI_U32 id = 0xFFFFFFFFUL;

                if (got == 0 && dev == 0 && fn == 0) {
                    if (bus == 0) {
                        return 0;
                    }
                    dev = 32;
                    break;
                }
                if (got >= 4) {
                    id = (RDCU_EHCI_U32)hdr[0] | ((RDCU_EHCI_U32)hdr[1] << 8) |
                         ((RDCU_EHCI_U32)hdr[2] << 16) | ((RDCU_EHCI_U32)hdr[3] << 24);
                    if ((id & 0xFFFFUL) == 0xFFFFUL) {
                        id = 0xFFFFFFFFUL;
                    }
                }
                if (id != 0xFFFFFFFFUL && id != 0 && got >= Len) {
                    RDCU_EHCI_U32 cls = (RDCU_EHCI_U32)hdr[8] | ((RDCU_EHCI_U32)hdr[9] << 8) |
                                        ((RDCU_EHCI_U32)hdr[10] << 16) | ((RDCU_EHCI_U32)hdr[11] << 24);
                    RDCU_EHCI_U32 bar = (RDCU_EHCI_U32)hdr[16] | ((RDCU_EHCI_U32)hdr[17] << 8) |
                                        ((RDCU_EHCI_U32)hdr[18] << 16) | ((RDCU_EHCI_U32)hdr[19] << 24);
                    RDCU_EHCI_U32 bar4 = 0;
                    int match;

                    if (Len >= RDCU_EHCI_FIND_HC_HDR_LEN) {
                        bar4 = (RDCU_EHCI_U32)hdr[32] | ((RDCU_EHCI_U32)hdr[33] << 8) |
                               ((RDCU_EHCI_U32)hdr[34] << 16) | ((RDCU_EHCI_U32)hdr[35] << 24);
                    }
                    if (EhciOnly) {
                        match = RdcuEhciIsOwned(cls, bar, &Raw, 1);
                    } else {
                        match = RdcuEhciHcIsOwned(cls, bar, bar4, &Raw, &kind, 1);
                    }
                    if (match) {
                        *Bus = bus;
                        *Dev = dev;
                        *Fn = fn;
                        *ClassReg = cls;
                        return 1;
                    }
                }
                if (fn == 0 && (id == 0xFFFFFFFFUL || id == 0 || got <= RDCU_EHCI_HDR_TYPE ||
                                (hdr[RDCU_EHCI_HDR_TYPE] & 0x80) == 0)) {
                    break;
                }
            }
        }
    }
    return 0;
}

/* IRQL: as Read needs; no lock held by this function. */
int RdcuEhciFindController(RDCU_EHCI_CFG_READ Read, void *Ctx, RDCU_EHCI_U32 MaxBus,
                           RDCU_EHCI_U32 Raw, RDCU_EHCI_U32 *Bus, RDCU_EHCI_U32 *Dev,
                           RDCU_EHCI_U32 *Fn)
{
    RDCU_EHCI_U32 cls;

    return FindWalk(Read, Ctx, MaxBus, Raw, RDCU_WINDOW_MEMORY, 1, RDCU_EHCI_FIND_HDR_LEN,
                    Bus, Dev, Fn, &cls);
}

/* IRQL: as Read needs; no lock held by this function. */
int RdcuEhciFindHc(RDCU_EHCI_CFG_READ Read, void *Ctx, RDCU_EHCI_U32 MaxBus,
                   RDCU_EHCI_U32 Raw, RDCU_EHCI_U32 Kind, RDCU_EHCI_U32 *Bus,
                   RDCU_EHCI_U32 *Dev, RDCU_EHCI_U32 *Fn, RDCU_EHCI_U32 *ClassReg)
{
    if (Kind != RDCU_WINDOW_MEMORY && Kind != RDCU_WINDOW_IO) {
        return 0;
    }
    return FindWalk(Read, Ctx, MaxBus, Raw, Kind, 0, RDCU_EHCI_FIND_HC_HDR_LEN,
                    Bus, Dev, Fn, ClassReg);
}

/* The text an id is built into: Used counts every byte, written or not. */
typedef struct _RDCU_EHCI_TEXT {
    char           *Out;
    RDCU_EHCI_U32   Capacity;
    RDCU_EHCI_U32   Used;
} RDCU_EHCI_TEXT;

/* IRQL: any. */
static void TextChar(RDCU_EHCI_TEXT *T, char C)
{
    if (T->Used < T->Capacity) {
        T->Out[T->Used] = C;
    }
    T->Used++;
}

/* IRQL: any. */
static void TextStr(RDCU_EHCI_TEXT *T, const char *S)
{
    while (*S != 0) {
        TextChar(T, *S++);
    }
}

/* IRQL: any. */
static void TextHex4(RDCU_EHCI_TEXT *T, RDCU_EHCI_U32 V)
{
    static const char hex[] = "0123456789ABCDEF";
    int i;

    for (i = 3; i >= 0; i--) {
        TextChar(T, hex[(V >> (4 * i)) & 15UL]);
    }
}

/* PREFIX&VID_vvvv&PID_pppp. IRQL: any. */
static void TextVidPid(RDCU_EHCI_TEXT *T, const char *Prefix, const RDCU_EHCI_U8 *Desc)
{
    TextStr(T, Prefix);
    TextStr(T, "&VID_");
    TextHex4(T, (RDCU_EHCI_U32)Desc[8] | ((RDCU_EHCI_U32)Desc[9] << 8));
    TextStr(T, "&PID_");
    TextHex4(T, (RDCU_EHCI_U32)Desc[10] | ((RDCU_EHCI_U32)Desc[11] << 8));
}

/* IRQL: any. */
int RdcuEhciNodeId(int Node, int Which, const RDCU_EHCI_U8 *Desc, char *Out,
                   RDCU_EHCI_U32 Capacity, RDCU_EHCI_U32 *Used)
{
    RDCU_EHCI_TEXT t;
    const char *prefix;

    if (Used == 0 || Desc == 0 || (Out == 0 && Capacity != 0) ||
        (Node != RDCU_EHCI_NODE_HUB && Node != RDCU_EHCI_NODE_COMPOSITE)) {
        return RDCU_EHCI_ID_BAD_PARAM;
    }
    prefix = (Node == RDCU_EHCI_NODE_HUB) ? RDCU_EHCI_ID_HUB : RDCU_EHCI_ID_COMPOSITE;
    t.Out = Out;
    t.Capacity = Capacity;
    t.Used = 0;
    if (Which == RDCU_EHCI_ID_DEVICE) {
        TextVidPid(&t, prefix, Desc);
        TextChar(&t, 0);
    } else if (Which == RDCU_EHCI_ID_HARDWARE) {
        TextVidPid(&t, prefix, Desc);
        TextStr(&t, "&REV_");
        TextHex4(&t, (RDCU_EHCI_U32)Desc[12] | ((RDCU_EHCI_U32)Desc[13] << 8));
        TextChar(&t, 0);
        TextVidPid(&t, prefix, Desc);
        TextChar(&t, 0);
        TextStr(&t, prefix);
        TextChar(&t, 0);
        TextChar(&t, 0);
    } else {
        return RDCU_EHCI_ID_BAD_PARAM;
    }
    *Used = t.Used;
    return (t.Used > Capacity) ? RDCU_EHCI_ID_TOO_SMALL : RDCU_EHCI_ID_OK;
}

/* IRQL: any. */
int RdcuEhciParentKind(int Function, int HasParentHub)
{
    if (Function) {
        return RDCU_EHCI_PARENT_COMPOSITE;
    }
    return HasParentHub ? RDCU_EHCI_PARENT_HUB : RDCU_EHCI_PARENT_ROOT;
}

/* IRQL: any; no lock needed. */
int RdcuEhciNodeDeletable(int Present, int Reported, int Missing, int RemoveReceived,
                         int PnpBusy, int FinalRemove, int Caller)
{
    if (Present || PnpBusy) {
        return 0;
    }
    if (Caller == RDCU_EHCI_DELETE_PARENT) {
        return !Reported || RemoveReceived;
    }
    if (Caller == RDCU_EHCI_DELETE_PASS) {
        return !Reported || (!FinalRemove && Missing && RemoveReceived);
    }
    return FinalRemove && Missing && RemoveReceived;
}

/* IRQL: any. */
int RdcuEhciRootHubDropDeletes(int Reported, int RemoveReceived, int EverStarted,
                               int SurpriseReceived, int Nt)
{
    return !Reported || RemoveReceived || (Nt && !EverStarted && !SurpriseReceived);
}

/* IRQL: any; no lock held. */
int RdcuEhciPlatSide(int Vmm, int Nt)
{
    if (Nt && !Vmm) {
        return RDCU_EHCI_PLAT_NT;
    }
    if (Vmm && !Nt) {
        return RDCU_EHCI_PLAT_VMM;
    }
    return RDCU_EHCI_PLAT_REFUSE;
}

/* A waiter off the queue. The next first waiter has its own passes. IRQL:
   any; the gate's spin lock held. */
static void CoreGateUnlink(RDCU_EHCI_CGATE *G, RDCU_EHCI_CWAITER *W)
{
    RDCU_EHCI_CWAITER *prev = 0;
    RDCU_EHCI_CWAITER *at = G->First;

    while (at != 0 && at != W) {
        prev = at;
        at = at->Next;
    }
    if (at == 0) {
        return;
    }
    if (prev == 0) {
        G->First = W->Next;
        G->Passes = 0;
        G->Lost = 0;
        G->Refused = 0;
        G->Late = 0;
    } else {
        prev->Next = W->Next;
    }
    if (G->Last == W) {
        G->Last = prev;
    }
    W->Next = 0;
    W->Queued = 0;
    W->Woken = 0;
}

/* A waiter to the end of the queue. IRQL: any; the gate's spin lock held. */
static void CoreGateAppend(RDCU_EHCI_CGATE *G, RDCU_EHCI_CWAITER *W)
{
    W->Next = 0;
    W->Queued = 1;
    W->Woken = 0;
    if (G->Last != 0) {
        G->Last->Next = W;
    } else {
        G->First = W;
    }
    G->Last = W;
}

/* rdcu_ehci_pure.h: a thread's entry, its record queued when it must wait.
   A queued thread takes a free gate as the first, or when it was woken: the
   timer may have moved it back since, and a wake must not be wasted while
   nobody is in. IRQL: any; the gate's spin lock held. */
int RdcuEhciCoreGateEnter(RDCU_EHCI_CGATE *G, RDCU_EHCI_CWAITER *W)
{
    if (!G->Held) {
        if (W->Queued) {
            if (G->First == W || W->Woken) {
                CoreGateUnlink(G, W);
                G->Held = 1;
                G->Turns++;
                return RDCU_EHCI_CGATE_TAKEN;
            }
        } else if (G->First == 0 || G->Passes < RDCU_EHCI_CGATE_PASSES) {
            if (G->First != 0) {
                G->Passes++;
            }
            G->Held = 1;
            G->Turns++;
            return RDCU_EHCI_CGATE_TAKEN;
        }
    }
    if (!W->Queued) {
        CoreGateAppend(G, W);
    } else {
        if (G->First == W) {
            G->Late = 0;
            if (G->ByDpc && W->Woken) {
                G->Lost++;
            }
        }
        W->Woken = 0;
    }
    return RDCU_EHCI_CGATE_WAIT;
}

/* rdcu_ehci_pure.h: a DPC's try; a failed try leaves the mark the release
   reads under the same lock, so no poll is lost between them. A free gate
   is refused only for a first waiter that DPCs of another processor have
   kept out though it runs (Lost); the tick ends that where it does not
   come. IRQL: any; the gate's spin lock held. */
int RdcuEhciCoreGateTry(RDCU_EHCI_CGATE *G)
{
    if (G->Held || (G->First != 0 && G->Lost >= RDCU_EHCI_CGATE_LOST)) {
        G->Missed = 1;
        if (!G->Held) {
            G->Refused = 1;
        }
        return RDCU_EHCI_CGATE_MARKED;
    }
    G->Held = 1;
    G->ByDpc = 1;
    return RDCU_EHCI_CGATE_TAKEN;
}

/* What is owed once the gate is free: the first waiter's wake, and the
   poll of a DPC that was turned away. IRQL: any; the gate's spin lock
   held. */
static int CoreGateOwed(RDCU_EHCI_CGATE *G)
{
    int r = 0;

    if (G->First != 0) {
        G->First->Woken = 1;
        r = RDCU_EHCI_CGATE_WAKE;
    }
    if (G->Missed) {
        G->Missed = 0;
        r |= RDCU_EHCI_CGATE_QUEUE;
    }
    return r;
}

/* rdcu_ehci_pure.h: the release, a thread's or a DPC's. First is woken at
   every release, so a waiter that queued before this release and has not
   yet waited finds its event set. IRQL: any; the gate's spin lock held. */
int RdcuEhciCoreGateLeave(RDCU_EHCI_CGATE *G)
{
    G->Held = 0;
    G->ByDpc = 0;
    return CoreGateOwed(G);
}

/* rdcu_ehci_pure.h: a waiter leaves without the gate. A free gate may have
   been kept for it, so the first that remains is woken. IRQL: any; the
   gate's spin lock held. */
int RdcuEhciCoreGateGiveUp(RDCU_EHCI_CGATE *G, RDCU_EHCI_CWAITER *W)
{
    CoreGateUnlink(G, W);
    return G->Held ? 0 : CoreGateOwed(G);
}

/* rdcu_ehci_pure.h: the timer's look, at even times, whether or not the
   gate is held then. A first waiter that was woken and does not come is one
   the system does not let run (Windows ME can hold a thread so). It must
   not keep the others out with it. It keeps its wake: should it run after
   all, it need not wait again. A waiter that came and found the gate held
   is not late, however long the hold. While the gate is held the release
   wakes and queues. IRQL: any; the gate's spin lock held. */
int RdcuEhciCoreGateTick(RDCU_EHCI_CGATE *G)
{
    RDCU_EHCI_CWAITER *w = G->First;
    int due = 0;

    if (w == 0) {
        return 0;
    }
    if (G->Refused) {
        G->Refused = 0;         /* DPCs stood back long enough */
        G->Lost = 0;
        due = 1;
    }
    if (w->Woken && ++G->Late >= RDCU_EHCI_CGATE_LATE) {
        CoreGateUnlink(G, w);
        CoreGateAppend(G, w);
        w->Woken = 1;
        due = 1;
    }
    return due && !G->Held ? CoreGateOwed(G) : 0;
}

/* rdcu_ehci_pure.h. IRQL: any; no lock held. */
int RdcuEhciTimerPolls(RDCU_EHCI_U32 Now, RDCU_EHCI_U32 PassAt, RDCU_EHCI_U32 StallMs)
{
    return (RDCU_EHCI_U32)(Now - PassAt) > StallMs;
}

/* IRQL: any. */
int RdcuEhciDirtyAdd(void **Set, RDCU_EHCI_U32 *Count, RDCU_EHCI_U32 Max, void *Item)
{
    RDCU_EHCI_U32 i;

    if (Item == 0) {
        return 1;
    }
    for (i = 0; i < *Count; i++) {
        if (Set[i] == Item) {
            return 1;
        }
    }
    if (*Count >= Max) {
        return 0;
    }
    Set[(*Count)++] = Item;
    return 1;
}

/* IRQL: as the callbacks'. */
void RdcuEhciPassEnd(void **Set, RDCU_EHCI_U32 Count, int Overflow,
                     RDCU_EHCI_PASS_ALL InvalidateAll, RDCU_EHCI_PASS_ONE Invalidate,
                     RDCU_EHCI_PASS_ALL DeleteDue, void *Ctx)
{
    RDCU_EHCI_U32 i;

    if (Overflow) {
        InvalidateAll(Ctx);
    }
    for (i = 0; i < Count; i++) {
        Invalidate(Ctx, Set[i]);
    }
    DeleteDue(Ctx);
}

/* IRQL: any. */
int RdcuEhciQueueCancel(int Cancel, int RoutineTakenBack)
{
    if (!Cancel) {
        return RDCU_EHCI_QUEUE_KEEP;
    }
    return RoutineTakenBack ? RDCU_EHCI_QUEUE_UNDO : RDCU_EHCI_QUEUE_LEAVE;
}

/* The tail insert in the shape the kit's macro has (issue 0022): it names
   its entry argument four times, so the entry must be a plain variable. */
#define LINK_INSERT_TAIL(Head, Entry) {         \
        RDCU_EHCI_LINK *h_ = (Head);            \
        RDCU_EHCI_LINK *b_ = h_->Blink;         \
        (Entry)->Flink = h_;                    \
        (Entry)->Blink = b_;                    \
        b_->Flink = (Entry);                    \
        h_->Blink = (Entry);                    \
    }

/* The first entry of Head, unlinked. IRQL: any. */
static RDCU_EHCI_LINK *LinkRemoveHead(RDCU_EHCI_LINK *Head)
{
    RDCU_EHCI_LINK *e = Head->Flink;

    e->Blink->Flink = e->Flink;
    e->Flink->Blink = e->Blink;
    return e;
}

/* IRQL: any. */
void RdcuEhciLinkAppendAll(RDCU_EHCI_LINK *To, RDCU_EHCI_LINK *From)
{
    while (From->Flink != From) {
        RDCU_EHCI_LINK *e = LinkRemoveHead(From);

        LINK_INSERT_TAIL(To, e);
    }
}

/* ------------------------------------------------------------------ */
/* A devnode kept across its controller's stop (issue 0018)             */
/* ------------------------------------------------------------------ */

/* IRQL: any. */
int RdcuEhciDormantKeep(int Reported, int PnpStopped, int RemoveReceived)
{
    return Reported && PnpStopped && !RemoveReceived;
}

/* IRQL: any. */
int RdcuEhciHubKeep(int Dormant, int Retired, int Reported, int PnpStopped, int RemoveReceived)
{
    if (Retired) {
        return 0;
    }
    return Dormant || RdcuEhciDormantKeep(Reported, PnpStopped, RemoveReceived);
}

/* IRQL: any. */
int RdcuEhciDormantFound(int SameInstance, int SameDevice, int SamePlace, int Parent)
{
    if (!SameInstance) {
        return RDCU_EHCI_FOUND_NONE;
    }
    if (!SameDevice || !SamePlace || Parent == RDCU_EHCI_PARENT_OTHER) {
        return RDCU_EHCI_FOUND_REPLACED;
    }
    return Parent == RDCU_EHCI_PARENT_OK ? RDCU_EHCI_FOUND_REVIVE : RDCU_EHCI_FOUND_WAIT;
}

/* IRQL: any. */
int RdcuEhciSamePlace(const RDCU_EHCI_PLACE *A, const RDCU_EHCI_PLACE *B)
{
    RDCU_EHCI_U32 i;

    if (A->Pci != B->Pci || A->Ports != B->Ports || A->Ports == 0 || A->Ports > RDCU_EHCI_PATH_MAX) {
        return 0;
    }
    for (i = 0; i < A->Ports; i++) {
        if (A->Path[i] != B->Path[i]) {
            return 0;
        }
    }
    return 1;
}

/* IRQL: any. */
int RdcuEhciHubSameInstance(int SerialA, int SerialB, int SerialsEqual, int SameParent, int SamePort)
{
    if (SerialA || SerialB) {
        return SerialA && SerialB && SerialsEqual;
    }
    return SameParent && SamePort;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciCfgFindIface(const RDCU_EHCI_U8 *Cfg, RDCU_EHCI_U32 Len, RDCU_EHCI_U32 Num,
                                   RDCU_EHCI_U32 Alt)
{
    RDCU_EHCI_U32 at;

    if (Cfg == 0 || Len < 9) {
        return RDCU_EHCI_CFG_NONE;
    }
    at = Cfg[0];
    while (at + 2 <= Len && Cfg[at] != 0 && at + Cfg[at] <= Len) {
        if (Cfg[at + 1] == 4 && Cfg[at] >= 9 && Cfg[at + 2] == Num && Cfg[at + 3] == Alt) {
            return at;
        }
        at += Cfg[at];
    }
    return RDCU_EHCI_CFG_NONE;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciCfgEndpoint(const RDCU_EHCI_U8 *Cfg, RDCU_EHCI_U32 Len, RDCU_EHCI_U32 Offset,
                                  RDCU_EHCI_U32 Which)
{
    RDCU_EHCI_U32 at;
    RDCU_EHCI_U32 n = 0;

    if (Cfg == 0 || Offset >= Len || Cfg[Offset] == 0 || Offset + Cfg[Offset] > Len) {
        return RDCU_EHCI_CFG_NONE;
    }
    at = Offset + Cfg[Offset];
    while (at + 2 <= Len && Cfg[at] != 0 && at + Cfg[at] <= Len && Cfg[at + 1] != 4) {
        if (Cfg[at + 1] == 5 && Cfg[at] >= 7) {
            if (n == Which) {
                return at;
            }
            n++;
        }
        at += Cfg[at];
    }
    return RDCU_EHCI_CFG_NONE;
}

/* IRQL: any; takes no lock, the caller's own (the core's mutex) allowed. */
RDCU_EHCI_U32 RdcuEhciSelectWalk(RDCU_EHCI_SEL *S, const RDCU_EHCI_U8 *Config,
                                 RDCU_EHCI_U32 Length,
                                 const RDCU_EHCI_U8 *List, RDCU_EHCI_U32 ListBytes,
                                 RDCU_EHCI_U32 Fixed, RDCU_EHCI_U32 PipeBytes)
{
    RDCU_EHCI_U32 total;
    RDCU_EHCI_U32 count = 0;
    RDCU_EHCI_U32 seen = 0;
    RDCU_EHCI_U32 reach;

    S->Total = 0;
    S->Value = 0;
    S->Count = 0;
    S->Verdict = RDCU_EHCI_SEL_OK;
    if (Config == 0) {
        return RDCU_EHCI_SEL_OK;        /* the unconfigure: nothing to judge */
    }
    if (Length < 9 || Config[0] < 9 || Config[1] != 2) {
        S->Verdict = RDCU_EHCI_SEL_REFUSED;
        return RDCU_EHCI_SEL_REFUSED;
    }
    total = (RDCU_EHCI_U32)Config[2] | ((RDCU_EHCI_U32)Config[3] << 8);
    if (total < 9 || total != Length || total > RDCU_EHCI_SEL_TOTAL_MAX) {
        S->Verdict = RDCU_EHCI_SEL_REFUSED;
        return RDCU_EHCI_SEL_REFUSED;
    }
    S->Total = total;
    S->Value = Config[5];
    /* The bytes the core's own walk reaches (UsbNextDesc): it stops at a
       descriptor shorter than 2 bytes or running past the end, so an
       interface or endpoint after it is not there for the core either. */
    reach = Config[0];
    while (reach + 2 <= Length && Config[reach] >= 2 && Config[reach] <= Length - reach) {
        reach += Config[reach];
    }
    while (ListBytes != 0) {
        RDCU_EHCI_U32 entry;
        RDCU_EHCI_U32 at;

        if (ListBytes < Fixed) {
            S->Verdict = RDCU_EHCI_SEL_REFUSED;
            return RDCU_EHCI_SEL_REFUSED;
        }
        entry = (RDCU_EHCI_U32)List[0] | ((RDCU_EHCI_U32)List[1] << 8);
        if (entry == 0) {
            break;                      /* the terminator */
        }
        if (entry < Fixed || entry > ListBytes) {
            S->Verdict = RDCU_EHCI_SEL_REFUSED;
            return RDCU_EHCI_SEL_REFUSED;
        }
        if (List[2] >= 32 || count >= RDCU_EHCI_SEL_PAIRS_MAX) {
            S->Verdict = RDCU_EHCI_SEL_REFUSED;    /* a 256th entry, or an interface of 32 or more */
            return RDCU_EHCI_SEL_REFUSED;
        }
        at = RdcuEhciCfgFindIface(Config, reach, List[2], List[3]);
        if (at == RDCU_EHCI_CFG_NONE || Config[at + 4] > (entry - Fixed) / PipeBytes) {
            S->Verdict = RDCU_EHCI_SEL_REFUSED;    /* the descriptor lacks it, or the entry is short of its endpoints */
            return RDCU_EHCI_SEL_REFUSED;
        }
        /* The core's Twice pre-check (rdcudev.c at 1126f4cd): number
           and direction identify an endpoint; endpoint zero is excluded.
           Walk all descriptors until the next interface, as the core does,
           rather than stopping at bNumEndpoints. Refuse before any close. */
        at += Config[at];
        while (at + 2 <= reach && Config[at] >= 2 &&
               Config[at] <= reach - at && Config[at + 1] != 4) {
            if (Config[at + 1] == 5 && Config[at] >= 7 && (Config[at + 2] & 15) != 0) {
                RDCU_EHCI_U32 bit = 1UL << ((Config[at + 2] & 15) |
                                               ((Config[at + 2] & 128) ? 16 : 0));
                if ((seen & bit) != 0) {
                    S->Verdict = RDCU_EHCI_SEL_REFUSED;
                    return RDCU_EHCI_SEL_REFUSED;
                }
                seen |= bit;
            }
            at += Config[at];
        }
        S->Pairs[2 * count] = List[2];
        S->Pairs[2 * count + 1] = List[3];
        count++;
        List += entry;
        ListBytes -= entry;
    }
    S->Count = count;
    return RDCU_EHCI_SEL_OK;
}

/* The URB functions of the USB 2.0 kit a ghost names (usbdi.h). */
#define GHOST_URB_SELECT_CONFIGURATION          0x0000
#define GHOST_URB_ABORT_PIPE                    0x0002
#define GHOST_URB_CONTROL_TRANSFER              0x0008
#define GHOST_URB_BULK_OR_INTERRUPT_TRANSFER    0x0009
#define GHOST_URB_ISOCH_TRANSFER                0x000A
#define GHOST_URB_GET_DESCRIPTOR_FROM_DEVICE    0x000B
#define GHOST_URB_RESET_PIPE                    0x001E
#define GHOST_URB_SYNC_RESET_PIPE               0x0030
#define GHOST_URB_SYNC_CLEAR_STALL              0x0031

/* IRQL: any. */
int RdcuEhciGhostUrb(RDCU_EHCI_U32 Function)
{
    switch (Function) {
    case GHOST_URB_SELECT_CONFIGURATION:
        return RDCU_EHCI_GHOST_SELECT;
    case GHOST_URB_BULK_OR_INTERRUPT_TRANSFER:
    case GHOST_URB_ISOCH_TRANSFER:
        return RDCU_EHCI_GHOST_HOLD;
    case GHOST_URB_ABORT_PIPE:
    case GHOST_URB_RESET_PIPE:
    case GHOST_URB_SYNC_RESET_PIPE:
    case GHOST_URB_SYNC_CLEAR_STALL:
        return RDCU_EHCI_GHOST_ABORT;
    case GHOST_URB_CONTROL_TRANSFER:
    case GHOST_URB_GET_DESCRIPTOR_FROM_DEVICE:
        return RDCU_EHCI_GHOST_CONTROL;
    default:
        return RDCU_EHCI_GHOST_REFUSE;
    }
}

/* Two strings of the core's equal up to their NUL or RDCU_EHCI_TEXT_MAX
   bytes; NULL as empty. IRQL: any. */
static int SameText(const char *A, const char *B)
{
    RDCU_EHCI_U32 i;

    if (A == 0) {
        A = "";
    }
    if (B == 0) {
        B = "";
    }
    for (i = 0; i < RDCU_EHCI_TEXT_MAX; i++) {
        if (A[i] != B[i]) {
            return 0;
        }
        if (A[i] == 0) {
            break;
        }
    }
    return 1;
}

/* IRQL: any. */
int RdcuEhciSameDevice(const RDCU_EHCI_DEVID *Kept, const RDCU_EHCI_DEVID *Found)
{
    RDCU_EHCI_U32 i;

    if (Kept->DevDesc == 0 || Found->DevDesc == 0) {
        return 0;
    }
    for (i = 0; i < 18; i++) {
        if (Kept->DevDesc[i] != Found->DevDesc[i]) {
            return 0;
        }
    }
    if (Kept->ConfigLen != Found->ConfigLen || Kept->ConfigValue != Found->ConfigValue ||
        Kept->Speed != Found->Speed) {
        return 0;
    }
    if (Kept->ConfigLen != 0) {
        if (Kept->Config == 0 || Found->Config == 0) {
            return 0;
        }
        for (i = 0; i < Kept->ConfigLen; i++) {
            if (Kept->Config[i] != Found->Config[i]) {
                return 0;
            }
        }
    }
    return SameText(Kept->Product, Found->Product) && SameText(Kept->Serial, Found->Serial) &&
           SameText(Kept->Mfg, Found->Mfg);
}

/* IRQL: any. */
int RdcuEhciDormantStart(int Dormant, RDCU_EHCI_U32 Waited, RDCU_EHCI_U32 Bound)
{
    if (!Dormant) {
        return RDCU_EHCI_DSTART_ANSWER;
    }
    return Waited >= Bound ? RDCU_EHCI_DSTART_EXPIRE : RDCU_EHCI_DSTART_WAIT;
}

/* ------------------------------------------------------------------ */
/* The controller FDO's power path (design record 0015, section 5.4)    */
/* ------------------------------------------------------------------ */

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciSleepDState(RDCU_EHCI_U32 System, const RDCU_EHCI_U32 *DeviceState)
{
    RDCU_EHCI_U32 d;

    if (System == RDCU_EHCI_S_WORKING) {
        return RDCU_EHCI_D0;
    }
    if (System < RDCU_EHCI_S_SLEEP1 || System > RDCU_EHCI_S_SHUTDOWN) {
        return RDCU_EHCI_D3;
    }
    d = DeviceState[System];
    if (d == RDCU_EHCI_D1 || d == RDCU_EHCI_D2 || d == RDCU_EHCI_D3) {
        return d;
    }
    return RDCU_EHCI_D3;
}

/* IRQL: any. */
int RdcuEhciPowerAction(int Started, RDCU_EHCI_U32 DState, RDCU_EHCI_U32 Minor,
                        RDCU_EHCI_U32 Type, RDCU_EHCI_U32 State)
{
    if (Minor == RDCU_EHCI_MN_QUERY && Type == RDCU_EHCI_T_SYSTEM && Started &&
        State >= RDCU_EHCI_S_SLEEP1 && State <= RDCU_EHCI_S_SHUTDOWN) {
        return RDCU_EHCI_PA_QUERY;
    }
    if (Minor != RDCU_EHCI_MN_SET) {
        return RDCU_EHCI_PA_PASS;
    }
    if (Type == RDCU_EHCI_T_SYSTEM) {
        if (!Started) {
            return RDCU_EHCI_PA_PASS;
        }
        if (State == RDCU_EHCI_S_WORKING) {
            return RDCU_EHCI_PA_WAKE;
        }
        if (State >= RDCU_EHCI_S_SLEEP1 && State <= RDCU_EHCI_S_HIBERNATE) {
            return RDCU_EHCI_PA_SLEEP;
        }
        if (State == RDCU_EHCI_S_SHUTDOWN) {
            return RDCU_EHCI_PA_SHUTDOWN;
        }
        return RDCU_EHCI_PA_PASS;
    }
    if (Type != RDCU_EHCI_T_DEVICE || State < RDCU_EHCI_D0 || State > RDCU_EHCI_D3) {
        return RDCU_EHCI_PA_PASS;
    }
    if (!Started || State == DState) {
        return RDCU_EHCI_PA_RECORD;
    }
    if (DState == RDCU_EHCI_D0) {
        return RDCU_EHCI_PA_SUSPEND;
    }
    if (State == RDCU_EHCI_D0 && DState >= RDCU_EHCI_D1 && DState <= RDCU_EHCI_D3) {
        return RDCU_EHCI_PA_RESUME;
    }
    return RDCU_EHCI_PA_RECORD;
}

/* IRQL: any. */
int RdcuEhciPowerActionHeld(int Started, RDCU_EHCI_U32 DState, int HeldS5, RDCU_EHCI_U32 Minor,
                            RDCU_EHCI_U32 Type, RDCU_EHCI_U32 State)
{
    if (HeldS5 && Started && Minor == RDCU_EHCI_MN_SET && Type == RDCU_EHCI_T_DEVICE &&
        State >= RDCU_EHCI_D1 && State <= RDCU_EHCI_D3) {
        return (DState == RDCU_EHCI_D0) ? RDCU_EHCI_PA_SHUTSTOP : RDCU_EHCI_PA_SHUTGONE;
    }
    return RdcuEhciPowerAction(Started, DState, Minor, Type, State);
}

/* IRQL: any. */
int RdcuEhciNodeSysAction(int Started, RDCU_EHCI_U32 Minor, RDCU_EHCI_U32 State)
{
    if (!Started || (Minor != RDCU_EHCI_MN_SET && Minor != RDCU_EHCI_MN_QUERY)) {
        return RDCU_EHCI_NODE_PASS;
    }
    if (State >= RDCU_EHCI_S_SLEEP1 && State <= RDCU_EHCI_S_HIBERNATE) {
        return RDCU_EHCI_NODE_D3;
    }
    if (State == RDCU_EHCI_S_WORKING && Minor == RDCU_EHCI_MN_SET) {
        return RDCU_EHCI_NODE_WAKE;
    }
    return RDCU_EHCI_NODE_PASS;
}

/* IRQL: any. */
int RdcuEhciStopGone(int Gone, RDCU_EHCI_U32 DState)
{
    return Gone || DState != RDCU_EHCI_D0;
}

/* IRQL: any. */
int RdcuEhciShutNoDevice(int Vmm, RDCU_EHCI_U32 State)
{
    return Vmm && State == RDCU_EHCI_S_SHUTDOWN;
}

/* IRQL: any; no lock held by this function, none asked of its caller. */
int RdcuEhciHandBack(int Point, int Gone, RDCU_EHCI_U32 HcsParams)
{
    if (Gone) {
        return 0;
    }
    if (Point == RDCU_EHCI_HB_S5 || Point == RDCU_EHCI_HB_REMOVE || Point == RDCU_EHCI_HB_START_FAILED) {
        /* a read of all ones has N_CC 15: companions present */
        return ((HcsParams >> 12) & 0xFUL) == 0;
    }
    return 0;
}

/* IRQL: any; no lock held by this function, none asked of its caller. */
int RdcuEhciHandBackHc(int Point, int Gone, RDCU_EHCI_U32 Type, RDCU_EHCI_U32 HcsParams)
{
    if (Type != RDCU_EHCI_HC_UHCI && Type != RDCU_EHCI_HC_OHCI) {
        return RdcuEhciHandBack(Point, Gone, HcsParams);
    }
    if (Gone) {
        return 0;
    }
    return Point == RDCU_EHCI_HB_S5 || Point == RDCU_EHCI_HB_REMOVE || Point == RDCU_EHCI_HB_START_FAILED;
}

/* IRQL: any. */
int RdcuEhciRundownDrop(long NewCount)
{
    return NewCount == 0;
}

/* IRQL: any. */
int RdcuEhciPowerPends(int Action)
{
    return Action != RDCU_EHCI_PA_PASS && Action != RDCU_EHCI_PA_RECORD;
}

/* IRQL: any. */
int RdcuEhciStartNextHere(int Path, int Place)
{
    int owner;

    switch (Path) {
    case RDCU_EHCI_PATH_PASS:       owner = RDCU_EHCI_AT_DISPATCH; break;
    case RDCU_EHCI_PATH_SX:         owner = RDCU_EHCI_AT_DCALLBACK; break;
    case RDCU_EHCI_PATH_S14_NOREQ:  owner = RDCU_EHCI_AT_DISPATCH_FAIL; break;
    case RDCU_EHCI_PATH_S5_NOREQ:   owner = RDCU_EHCI_AT_DISPATCH_FAIL; break;
    case RDCU_EHCI_PATH_S0:         owner = RDCU_EHCI_AT_DCALLBACK; break;
    case RDCU_EHCI_PATH_S0_NOD0:    owner = RDCU_EHCI_AT_SCOMPLETION; break;
    case RDCU_EHCI_PATH_SUSPEND:    owner = RDCU_EHCI_AT_DEV_ITEM; break;
    case RDCU_EHCI_PATH_RESUME:     owner = RDCU_EHCI_AT_DCOMPLETION; break;
    case RDCU_EHCI_PATH_SQ:         owner = RDCU_EHCI_AT_DCALLBACK; break;
    case RDCU_EHCI_PATH_SQ_NOREQ:   owner = RDCU_EHCI_AT_DISPATCH_FAIL; break;
    default:                        return 0;
    }
    return owner == Place;
}

/* Steps[0..Max) filled from a list ending in 0; the count. IRQL: any. */
static int PlanCopy(const RDCU_EHCI_U8 *From, RDCU_EHCI_U8 *Steps, int Max)
{
    int n = 0;

    while (From[n] != 0 && n < Max) {
        Steps[n] = From[n];
        n++;
    }
    return n;
}

static const RDCU_EHCI_U8 PlanSync[] = { RDCU_EHCI_STEP_SYNC, RDCU_EHCI_STEP_LOWER, 0 };
static const RDCU_EHCI_U8 PlanStoppedLower[] = { RDCU_EHCI_STEP_RELEASE, RDCU_EHCI_STEP_LOWER, 0 };
static const RDCU_EHCI_U8 PlanDropLineLower[] = { RDCU_EHCI_STEP_DROP_LINE, RDCU_EHCI_STEP_LOG,
                                                  RDCU_EHCI_STEP_LOWER, 0 };
static const RDCU_EHCI_U8 PlanLogStoppedLower[] = { RDCU_EHCI_STEP_LOG, RDCU_EHCI_STEP_RELEASE,
                                                    RDCU_EHCI_STEP_LOWER, 0 };
static const RDCU_EHCI_U8 PlanNone[] = { 0 };
static const RDCU_EHCI_U8 PlanStopped[] = { RDCU_EHCI_STEP_RELEASE, 0 };
static const RDCU_EHCI_U8 PlanLogStopped[] = { RDCU_EHCI_STEP_LOG, RDCU_EHCI_STEP_RELEASE, 0 };
static const RDCU_EHCI_U8 PlanGone[] = { RDCU_EHCI_STEP_STOP_GONE, RDCU_EHCI_STEP_RELEASE, 0 };

/* Section 5.4.6's rows of the suspend. IRQL: any; no lock required. */
int RdcuEhciSuspendPlan(int Status, RDCU_EHCI_U8 *Steps, int Max, RDCU_EHCI_U32 *Flags)
{
    switch (Status) {
    case RDCU_EHCI_R_OK:
        *Flags = 0;
        return PlanCopy(PlanSync, Steps, Max);
    case RDCU_EHCI_R_DMAKEPT:
    case RDCU_EHCI_R_NODEV:
        *Flags = RDCU_EHCI_F_NORESUME | RDCU_EHCI_F_REPORT | RDCU_EHCI_F_KEEP;
        return PlanCopy(PlanStoppedLower, Steps, Max);
    case RDCU_EHCI_R_IO:
        *Flags = RDCU_EHCI_F_NORESUME | RDCU_EHCI_F_REPORT;
        return PlanCopy(PlanStoppedLower, Steps, Max);
    case RDCU_EHCI_R_NOT_SUPPLIED:
    case RDCU_EHCI_R_BUSY:
        /* A refusal may leave the controller's interrupt source enabled. */
        *Flags = RDCU_EHCI_F_NORESUME;
        return PlanCopy(PlanDropLineLower, Steps, Max);
    default:
        *Flags = RDCU_EHCI_F_NORESUME | RDCU_EHCI_F_REPORT;
        return PlanCopy(PlanLogStoppedLower, Steps, Max);
    }
}

/* Section 5.4.6's rows of the resume. IRQL: any; no lock required. */
int RdcuEhciResumePlan(int Status, RDCU_EHCI_U8 *Steps, int Max, RDCU_EHCI_U32 *Flags)
{
    switch (Status) {
    case RDCU_EHCI_R_OK:
        *Flags = 0;
        return PlanCopy(PlanNone, Steps, Max);
    case RDCU_EHCI_R_LOST:
        *Flags = RDCU_EHCI_F_RESTART;
        return PlanCopy(PlanNone, Steps, Max);
    case RDCU_EHCI_R_DMAKEPT:
    case RDCU_EHCI_R_NODEV:
        *Flags = RDCU_EHCI_F_REPORT | RDCU_EHCI_F_KEEP;
        return PlanCopy(PlanStopped, Steps, Max);
    case RDCU_EHCI_R_IO:
        *Flags = RDCU_EHCI_F_REPORT;
        return PlanCopy(PlanStopped, Steps, Max);
    default:
        *Flags = RDCU_EHCI_F_REPORT;
        return PlanCopy(PlanLogStopped, Steps, Max);
    }
}

/* IRQL: any. */
int RdcuEhciGonePlan(RDCU_EHCI_U8 *Steps, int Max, RDCU_EHCI_U32 *Flags)
{
    *Flags = RDCU_EHCI_F_REPORT | RDCU_EHCI_F_KEEP;
    return PlanCopy(PlanGone, Steps, Max);
}

/* IRQL: any; no lock required. */
int RdcuEhciWakeGate(int LowerOk, int Suspended, int SleepStopped, RDCU_EHCI_U32 SuspendFlags)
{
    if (SleepStopped) {
        return LowerOk ? RDCU_EHCI_WAKE_START : RDCU_EHCI_WAKE_REPORT;
    }
    if (Suspended) {
        return LowerOk ? RDCU_EHCI_WAKE_RESUME : RDCU_EHCI_WAKE_GONE;
    }
    return (SuspendFlags & RDCU_EHCI_F_REPORT) ? RDCU_EHCI_WAKE_REPORT : RDCU_EHCI_WAKE_NONE;
}

/* IRQL: any. */
int RdcuEhciHeaderCheck(RDCU_EHCI_U32 StartBar, RDCU_EHCI_U32 StartCmd, RDCU_EHCI_U32 NowBar,
                        RDCU_EHCI_U32 NowCmd, RDCU_EHCI_U32 *WriteBar, RDCU_EHCI_U32 *WriteCmd)
{
    return RdcuEhciHeaderCheckKind(RDCU_WINDOW_MEMORY, StartBar, StartCmd, NowBar, NowCmd,
                                   WriteBar, WriteCmd);
}

/* IRQL: any; no lock held. */
RDCU_EHCI_U32 RdcuEhciHeaderBar(RDCU_EHCI_U32 Kind)
{
    return (Kind == RDCU_WINDOW_IO) ? 0x20UL : 0x10UL;
}

/* IRQL: any; no lock held. */
int RdcuEhciHeaderCheckKind(RDCU_EHCI_U32 Kind, RDCU_EHCI_U32 StartBar, RDCU_EHCI_U32 StartCmd,
                            RDCU_EHCI_U32 NowBar, RDCU_EHCI_U32 NowCmd,
                            RDCU_EHCI_U32 *WriteBar, RDCU_EHCI_U32 *WriteCmd)
{
    RDCU_EHCI_U32 en = (Kind == RDCU_WINDOW_IO) ? RDCU_EHCI_CMD_IOSE : RDCU_EHCI_CMD_MSE;

    NowCmd &= 0xFFFFUL;
    *WriteBar = StartBar;
    *WriteCmd = (NowCmd & ~en) | (StartCmd & en);
    if (NowBar == StartBar && (NowCmd & en) == (StartCmd & en)) {
        return RDCU_EHCI_HDR_SAME;
    }
    return RDCU_EHCI_HDR_WRITE;
}

/* IRQL: any; no lock required. */
int RdcuEhciRestartStep(int Stage, int Result, RDCU_EHCI_U32 *Flags)
{
    switch (Stage) {
    case RDCU_EHCI_RS_RELEASE:
        if (Result == RDCU_EHCI_R_OK) {
            return RDCU_EHCI_RS_START;
        }
        *Flags |= RDCU_EHCI_F_KEEP | RDCU_EHCI_F_REPORT;
        if (Result != RDCU_EHCI_R_DMAKEPT) {
            *Flags |= RDCU_EHCI_F_LOG;
        }
        return RDCU_EHCI_RS_DONE;
    case RDCU_EHCI_RS_START:
        if (Result != RDCU_EHCI_R_OK) {
            *Flags |= RDCU_EHCI_F_REPORT;
        }
        return RDCU_EHCI_RS_DONE;
    default:
        return RDCU_EHCI_RS_DONE;
    }
}

/* IRQL: any; no lock required. */
RDCU_EHCI_U32 RdcuEhciIrqDefault(int Present, RDCU_EHCI_U32 Value,
                              RDCU_EHCI_U32 Type)
{
    if (Present && (Value == 1 || Value == 2)) {
        return Value == 1 ? RDCU_IRQ_LINE : RDCU_IRQ_NONE;
    }
    (void)Type;
    return RDCU_IRQ_LINE;
}

/* IRQL: any; no lock required. */
RDCU_EHCI_U32 RdcuEhciIrqMode(RDCU_EHCI_U32 Preference, int Granted, int Message)
{
    return (Preference == RDCU_IRQ_LINE && Granted && !Message) ? RDCU_IRQ_LINE : RDCU_IRQ_NONE;
}

/* IRQL: any; no lock required. */
void RdcuEhciIrqParameters(unsigned Flags, unsigned Share, int *Latched, int *Shared)
{
    *Latched = (Flags & RDCU_EHCI_INT_LATCHED) != 0;
    *Shared = Share == RDCU_EHCI_INT_SHARE_SHARED;
}

/* IRQL: any; no lock required. */
RDCU_EHCI_U32 RdcuEhciIrqStartMode(int Connected)
{
    return Connected ? RDCU_IRQ_LINE : RDCU_IRQ_NONE;
}

/* IRQL: any; no lock required. */
int RdcuEhciIrqArmAt(RDCU_EHCI_U32 Step, int Connected)
{
    return Step == RDCU_STEP_BEFORE_ENABLE && Connected;
}

/* IRQL: any; no lock required. */
int RdcuEhciIrqSyncNeeded(int Connected)
{
    return Connected;
}

/* IRQL: any; no lock required. */
int RdcuEhciIrqDisconnectOwed(int Connected, int Polled)
{
    return Connected && Polled;
}

/* IRQL: any; no lock required. */
int RdcuEhciIrqLineActive(int Connected, int Polled, int Suspended, int Cancelled)
{
    return Connected && !Polled && !Suspended && !Cancelled;
}

/* A claim or a missing snapshot breaks the evidence for this span.
   Keep the first sample through short looks so that a busy worker cannot
   shorten the two-second span. IRQL: any; caller serializes access to Look. */
int RdcuEhciIrqStale(RDCU_EHCI_IRQ_STALE *Look, RDCU_EHCI_U32 PrevClaims,
                    RDCU_EHCI_U32 Claims, int HaveDone, RDCU_EHCI_U32 Done,
                    RDCU_EHCI_U32 NowMs)
{
    RDCU_EHCI_U32 prevDone;

    if (Claims != PrevClaims || !HaveDone) {
        Look->Looks = 0;
        return 0;
    }
    prevDone = Look->Looks == 0 ? Done : Look->PrevDone;
    if (Look->Looks == 0) {
        Look->FirstMs = NowMs;
        Look->FirstDone = Done;
    }
    if (Look->Looks < 3) {
        Look->Looks++;
    }
    Look->PrevDone = Done;
    if (Look->Looks < 3 || NowMs - Look->FirstMs < 2000UL) {
        return 0;
    }
    if (prevDone != Look->FirstDone) {
        return 1;
    }
    /* Keep a new completion for one look to let its interrupt arrive. */
    if (Claims != 0 && Done == Look->FirstDone) {
        Look->Looks = 1;
        Look->FirstMs = NowMs;
    }
    return 0;
}

/* The names of RDCU_EHCI_SETTING_NAMES, in its order. */
#define RDCU_EHCI_SETTING_NARROW(s) s,

static const char *const SettingNames[RDCU_EHCI_SETTING_COUNT] = {
    RDCU_EHCI_SETTING_NAMES(RDCU_EHCI_SETTING_NARROW)
};

/* IRQL: any; no lock held. */
static int SettingIs(const char *a, const char *b)
{
    while (*a != 0 && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciDebugLevel(RDCU_EHCI_U32 Value, RDCU_EHCI_U8 Present)
{
    static const RDCU_EHCI_U32 debugLevel[RDCU_LVL_LEVELS] = RDCU_LVL_TABLE_USB;

    return debugLevel[Present != 0 ? RDCU_LVL_FROM_STORED(Value) : RDCU_LVL_DEFAULT];
}

/* IRQL: any; no lock held by this function. */
RDCU_EHCI_U32 RdcuEhciSettingAnswer(const char *Name, RDCU_EHCI_U32 Default,
                                    const RDCU_EHCI_U32 *Values,
                                    const RDCU_EHCI_U8 *Present)
{
    int i;

    if (SettingIs("RdcUsbDebugLevel", Name)) {
        return RdcuEhciDebugLevel(Values[RDCU_EHCI_ROW_LOG], Present[RDCU_EHCI_ROW_LOG]);
    }

    for (i = 0; i < RDCU_EHCI_SETTING_COUNT; i++) {
        if (SettingIs(SettingNames[i], Name)) {
            return Present[i] != 0 ? Values[i] : Default;
        }
    }
    return Default;
}

/* IRQL: any. */
int RdcuEhciSystemOwnLog(RDCU_EHCI_U32 Value, RDCU_EHCI_U8 Present, int Logged)
{
    return Present != 0 && Value == 1 && !Logged;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciPmCap(const RDCU_EHCI_U8 *Hdr, RDCU_EHCI_U32 Len)
{
    RDCU_EHCI_U32 at;
    int hops;

    if (Len < 0x40 || (Hdr[0x06] & 0x10) == 0) {
        return 0;
    }
    at = (RDCU_EHCI_U32)Hdr[0x34] & 0xFCUL;
    for (hops = 0; hops < 48 && at >= 0x40; hops++) {
        if (at + 8 > Len) {
            return 0;
        }
        if (Hdr[at] == 0x01) {
            return at;
        }
        at = (RDCU_EHCI_U32)Hdr[at + 1] & 0xFCUL;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* UHCI and OHCI (design record 0052, step 1)                           */
/* ------------------------------------------------------------------ */

/* IRQL: any; no lock held. */
int RdcuEhciHcIsOwned(RDCU_EHCI_U32 ClassReg, RDCU_EHCI_U32 Bar0, RDCU_EHCI_U32 Bar4,
                      const RDCU_EHCI_U32 *Owned, const RDCU_EHCI_U8 *Kinds,
                      RDCU_EHCI_U32 Count)
{
    RDCU_EHCI_U32 start;
    RDCU_EHCI_U32 kind = RdcuHcWindow(ClassReg, Bar0, Bar4, &start);
    RDCU_EHCI_U32 i;

    if (kind == RDCU_WINDOW_NONE) {
        return 0;
    }
    for (i = 0; i < Count; i++) {
        if (Owned[i] != 0 && Owned[i] == start && (RDCU_EHCI_U32)Kinds[i] == kind) {
            return 1;
        }
    }
    return 0;
}

/* IRQL: any; no lock held. */
int RdcuEhciPortInWindow(RDCU_EHCI_U32 Port, RDCU_EHCI_U32 Size,
                         const RDCU_EHCI_U32 *Starts, const RDCU_EHCI_U32 *Lens,
                         const RDCU_EHCI_U8 *Kinds, RDCU_EHCI_U32 Count)
{
    RDCU_EHCI_U32 i;

    if (Size != 1 && Size != 2 && Size != 4) {
        return 0;
    }
    for (i = 0; i < Count; i++) {
        if (Kinds[i] != RDCU_WINDOW_IO || Starts[i] == 0 || Lens[i] < Size) {
            continue;
        }
        /* neither subtraction wraps: Port >= Starts[i] and Lens[i] >= Size
           are tested first */
        if (Port >= Starts[i] && Port - Starts[i] <= Lens[i] - Size) {
            return 1;
        }
    }
    return 0;
}

/* IRQL: any; takes and requires no lock. The driver caller holds
   CoreMutex and OwnedLock. */
RDCU_EHCI_U32 RdcuEhciPackPortWindow(RDCU_EHCI_U32 Base, RDCU_EHCI_U32 Length)
{
    if (Base == 0 || Base > RDCU_EHCI_PORT_LAST ||
        Length == 0 || Length > RDCU_EHCI_PORT_LAST ||
        Length - 1 > RDCU_EHCI_PORT_LAST - Base) {
        return 0;
    }
    return (Base << 16) | Length;
}

/* IRQL: any; takes and requires no lock. The ISR caller holds the
   interrupt object's lock. In a synchronized callback the initiating
   thread also holds CoreMutex and the controller lock. */
int RdcuEhciPackedPortContains(RDCU_EHCI_U32 Row, RDCU_EHCI_U32 Port, RDCU_EHCI_U32 Size)
{
    RDCU_EHCI_U32 base = Row >> 16;
    RDCU_EHCI_U32 length = Row & 0xFFFFUL;

    return (Size == 1 || Size == 2 || Size == 4) &&
           base != 0 && Size <= length && Port >= base &&
           Port - base <= length - Size;
}

/* IRQL: any; no lock held. */
RDCU_EHCI_U32 RdcuEhciPickWindow(const RDCU_EHCI_RES *Raw, const RDCU_EHCI_RES *Tr,
                                 RDCU_EHCI_U32 Count, RDCU_EHCI_U32 Vmm,
                                 RDCU_EHCI_U32 *Index, RDCU_EHCI_U32 *Kind)
{
    RDCU_EHCI_U32 i;

    *Index = 0;
    *Kind = RDCU_WINDOW_NONE;
    for (i = 0; i < Count; i++) {
        if (Raw[i].Kind == RDCU_WINDOW_MEMORY && Tr[i].Kind == RDCU_WINDOW_MEMORY) {
            *Index = i;
            *Kind = RDCU_WINDOW_MEMORY;
            /* VMM's MmMapIoSpace can truncate the translated address. */
            if (Raw[i].High != 0 || Raw[i].Low == 0 || (Vmm && Tr[i].High != 0)) {
                return RDCU_EHCI_PICK_HIGH;
            }
            return RDCU_EHCI_PICK_OK;
        }
    }
    for (i = 0; i < Count; i++) {
        if (Raw[i].Kind == RDCU_WINDOW_IO) {
            *Index = i;
            *Kind = RDCU_WINDOW_IO;
            if (Tr[i].Kind != RDCU_WINDOW_IO || Tr[i].Low != Raw[i].Low ||
                Tr[i].High != 0 || Raw[i].High != 0) {
                return RDCU_EHCI_PICK_PORT_XLATE;
            }
            if (Raw[i].Low == 0 || Raw[i].Length == 0 || Raw[i].Low > RDCU_EHCI_PORT_LAST ||
                Raw[i].Length - 1 > RDCU_EHCI_PORT_LAST - Raw[i].Low) {
                return RDCU_EHCI_PICK_PORT_RANGE;
            }
            return RDCU_EHCI_PICK_OK;
        }
    }
    return RDCU_EHCI_PICK_NONE;
}

/* ------------------------------------------------------------------ */
/* UHCI and OHCI (design record 0052, steps 2 and 3)                    */
/* ------------------------------------------------------------------ */

/* IRQL: any; no lock held. */
RDCU_EHCI_U32 RdcuEhciHcType(RDCU_EHCI_U32 ClassReg)
{
    switch (ClassReg >> 8) {
    case RDCU_EHCI_CLASS_UHCI:
        return RDCU_EHCI_HC_UHCI;
    case RDCU_EHCI_CLASS_OHCI:
        return RDCU_EHCI_HC_OHCI;
    case RDCU_EHCI_CLASS:
        return RDCU_EHCI_HC_EHCI;
    default:
        return RDCU_EHCI_HC_NONE;
    }
}

/* IRQL: any; no lock held. */
RDCU_EHCI_U32 RdcuEhciWindowType(RDCU_EHCI_U32 Kind)
{
    if (Kind == RDCU_WINDOW_IO) {
        return RDCU_EHCI_HC_UHCI;
    }
    if (Kind == RDCU_WINDOW_MEMORY) {
        return RDCU_EHCI_HC_EHCI;
    }
    return RDCU_EHCI_HC_NONE;
}

/* IRQL: any; no lock held. */
int RdcuEhciRootKind(RDCU_EHCI_U32 Type)
{
    return (Type == RDCU_EHCI_HC_UHCI || Type == RDCU_EHCI_HC_OHCI) ? RDCU_EHCI_ROOT_USB1
                                                                  : RDCU_EHCI_ROOT_USB2;
}

/* IRQL: any; no lock held. */
const char *RdcuEhciRootHubId(RDCU_EHCI_U32 Type)
{
    if (Type == RDCU_EHCI_HC_UHCI) {
        return RDCU_EHCI_ID_ROOT_HUB_UHCI;
    }
    if (Type == RDCU_EHCI_HC_OHCI) {
        return RDCU_EHCI_ID_ROOT_HUB_OHCI;
    }
    return RDCU_EHCI_ID_ROOT_HUB;
}

/* IRQL: any; no lock held. */
const char *RdcuEhciRootHubText(RDCU_EHCI_U32 Type)
{
    return (Type == RDCU_EHCI_HC_UHCI || Type == RDCU_EHCI_HC_OHCI) ? RDCU_EHCI_TEXT_ROOT_HUB_1X
                                                                  : RDCU_EHCI_TEXT_ROOT_HUB;
}

/* ------------------------------------------------------------------ */
/* The user-mode door (design record 0020)                             */
/* ------------------------------------------------------------------ */

/* Little-endian stores and a load, the byte order of every usbioctl.h
   structure the door writes; byte by byte because those layouts are
   pack(1) and their ULONGs fall on odd offsets. IRQL: any. */
static void DoorPut16(RDCU_EHCI_U8 *B, RDCU_EHCI_U32 Off, RDCU_EHCI_U32 V)
{
    B[Off] = (RDCU_EHCI_U8)(V & 0xFFUL);
    B[Off + 1] = (RDCU_EHCI_U8)((V >> 8) & 0xFFUL);
}

/* IRQL: any. */
static void DoorPut32(RDCU_EHCI_U8 *B, RDCU_EHCI_U32 Off, RDCU_EHCI_U32 V)
{
    DoorPut16(B, Off, V & 0xFFFFUL);
    DoorPut16(B, Off + 2, (V >> 16) & 0xFFFFUL);
}

/* IRQL: any. */
static RDCU_EHCI_U32 DoorGet32(const RDCU_EHCI_U8 *B, RDCU_EHCI_U32 Off)
{
    return (RDCU_EHCI_U32)B[Off] | ((RDCU_EHCI_U32)B[Off + 1] << 8) |
           ((RDCU_EHCI_U32)B[Off + 2] << 16) | ((RDCU_EHCI_U32)B[Off + 3] << 24);
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciDoorRoute(RDCU_EHCI_U32 Door, RDCU_EHCI_U32 Code)
{
    /* The method bits first (section 4.1): an answered function number
       sent METHOD_NEITHER would hand the door a user pointer it never
       probes, so the code is refused before its function is looked at. */
    if ((Code & 3UL) != 0) {
        return RDCU_EHCI_DR_REFUSE;
    }
    if (Door == RDCU_EHCI_DOOR_CTRL) {
        switch (Code) {
        case RDCU_EHCI_IOCTL_HCD_KEY:
            return RDCU_EHCI_DR_HCD_KEY;
        case RDCU_EHCI_IOCTL_ROOT_HUB_NAME:
            return RDCU_EHCI_DR_ROOT_NAME;
        case RDCU_EHCI_IOCTL_LOGX:
            return RDCU_EHCI_DR_LOGX;
        default:
            return RDCU_EHCI_DR_REFUSE;
        }
    }
    if (Door == RDCU_EHCI_DOOR_HUB) {
        switch (Code) {
        case RDCU_EHCI_IOCTL_NODE_INFO:
            return RDCU_EHCI_DR_NODE_INFO;
        case RDCU_EHCI_IOCTL_CONN_INFO:
            return RDCU_EHCI_DR_CONN_INFO;
        case RDCU_EHCI_IOCTL_CONN_INFO_EX:
            return RDCU_EHCI_DR_CONN_EX;
        case RDCU_EHCI_IOCTL_DESCRIPTOR:
            return RDCU_EHCI_DR_DESCRIPTOR;
        case RDCU_EHCI_IOCTL_CONN_NAME:
            return RDCU_EHCI_DR_CONN_NAME;
        case RDCU_EHCI_IOCTL_CONN_KEY:
            return RDCU_EHCI_DR_CONN_KEY;
        case RDCU_EHCI_IOCTL_HUB_CAPS:
            return RDCU_EHCI_DR_HUB_CAPS;
        case RDCU_EHCI_IOCTL_CONN_ATTR:
            return RDCU_EHCI_DR_CONN_ATTR;
        case RDCU_EHCI_IOCTL_HUB_CAPS_EX:
            return RDCU_EHCI_DR_HUB_CAPS_EX;
        default:
            return RDCU_EHCI_DR_REFUSE;
        }
    }
    return RDCU_EHCI_DR_REFUSE;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciDoorName(RDCU_EHCI_U8 *Out, RDCU_EHCI_U32 OutLen, RDCU_EHCI_U32 Header,
                               const RDCU_EHCI_U16 *Name, RDCU_EHCI_U32 Chars,
                               RDCU_EHCI_U32 *Info)
{
    RDCU_EHCI_U32 actual;
    RDCU_EHCI_U32 i;

    *Info = 0;
    if (Out == 0 || Header < 4 || OutLen < Header + 2) {
        return RDCU_EHCI_ST_BUFFER_TOO_SMALL;
    }
    actual = Header + (Chars + 1) * 2;
    DoorPut32(Out, Header - 4, actual);
    if (OutLen < actual) {
        /* The first call of the pair: the caller sizes its second from
           ActualLength, and an empty name keeps the answer a string. */
        DoorPut16(Out, Header, 0);
        *Info = Header + 2;
        return RDCU_EHCI_ST_SUCCESS;
    }
    for (i = 0; i < Chars; i++) {
        DoorPut16(Out, Header + i * 2, Name[i]);
    }
    DoorPut16(Out, Header + Chars * 2, 0);
    *Info = actual;
    return RDCU_EHCI_ST_SUCCESS;
}

/* Appends one character, keeping room for the NUL; 0 when it does not
   fit. IRQL: any. */
static int DoorFmtChar(RDCU_EHCI_U16 *Out, RDCU_EHCI_U32 Cap, RDCU_EHCI_U32 *Len,
                       RDCU_EHCI_U32 C)
{
    if (*Len + 1 >= Cap) {
        return 0;
    }
    Out[*Len] = (RDCU_EHCI_U16)C;
    (*Len)++;
    return 1;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciDoorFormat(RDCU_EHCI_U16 *Out, RDCU_EHCI_U32 Cap, const char *Prefix,
                                 const char *Stem, RDCU_EHCI_U32 N)
{
    char digits[11];
    RDCU_EHCI_U32 nd;
    RDCU_EHCI_U32 len;
    const char *s;

    nd = 0;
    do {
        digits[nd++] = (char)('0' + (int)(N % 10UL));
        N /= 10UL;
    } while (N != 0 && nd < sizeof(digits));
    len = 0;
    for (s = Prefix; *s != 0; s++) {
        if (!DoorFmtChar(Out, Cap, &len, (RDCU_EHCI_U32)(unsigned char)*s)) {
            return 0;
        }
    }
    for (s = Stem; *s != 0; s++) {
        if (!DoorFmtChar(Out, Cap, &len, (RDCU_EHCI_U32)(unsigned char)*s)) {
            return 0;
        }
    }
    while (nd > 0) {
        nd--;
        if (!DoorFmtChar(Out, Cap, &len, (RDCU_EHCI_U32)(unsigned char)digits[nd])) {
            return 0;
        }
    }
    Out[len] = 0;
    return len;
}

/* IRQL: any. */
void RdcuEhciRootHubDesc(RDCU_EHCI_U32 Ports, RDCU_EHCI_HUBDESC *D)
{
    D->Ports = Ports;
    /* Individual port power switching and over-current reporting, what an
       EHCI root port offers (PORTSC PP and OCA, EHCI 1.0, section
       2.3.9). */
    D->Characteristics = 0x0009UL;
    D->PowerGood = 10;
    D->Current = 0;
}

/* IRQL: any. */
int RdcuEhciHubDescParse(const RDCU_EHCI_U8 *Data, RDCU_EHCI_U32 Len, RDCU_EHCI_U32 Fallback,
                         RDCU_EHCI_HUBDESC *D)
{
    /* bLength is believed only within what arrived: a short read whose
       bLength claims more is the failed read of section 5.1. */
    if (Data == 0 || Len < 7 || Data[1] != 0x29 || Data[0] < 7 ||
        (RDCU_EHCI_U32)Data[0] > Len) {
        D->Ports = Fallback;
        D->Characteristics = 0;
        D->PowerGood = 0;
        D->Current = 0;
        return 0;
    }
    D->Ports = Data[2];
    D->Characteristics = (RDCU_EHCI_U32)Data[3] | ((RDCU_EHCI_U32)Data[4] << 8);
    D->PowerGood = Data[5];
    D->Current = Data[6];
    return 1;
}

/* IRQL: any. */
int RdcuEhciBusPowered(RDCU_EHCI_U32 Attributes)
{
    return (Attributes & 0x40UL) == 0;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciNodeInfo(RDCU_EHCI_U8 *Out, RDCU_EHCI_U32 OutLen, const RDCU_EHCI_HUBDESC *D,
                               int BusPowered, RDCU_EHCI_U32 *Info)
{
    RDCU_EHCI_U32 ports;
    RDCU_EHCI_U32 chars;
    RDCU_EHCI_U32 i;

    *Info = 0;
    if (Out == 0 || OutLen < RDCU_EHCI_NODE_INFO_BYTES) {
        return RDCU_EHCI_ST_BUFFER_TOO_SMALL;
    }
    for (i = 0; i < RDCU_EHCI_NODE_INFO_BYTES; i++) {
        Out[i] = 0;
    }
    ports = (D != 0) ? D->Ports : 0;
    if (ports > 255UL) {
        ports = 255UL;
    }
    chars = (D != 0) ? D->Characteristics : 0;
    /* Bytes 0 to 3 NodeType UsbHub (0); then usb100.h's
       USB_HUB_DESCRIPTOR, whose length counts the two port masks
       (DeviceRemovable, PortPwrCtrlMask), each a bit per port and one for
       the hub, left 0. */
    Out[4] = (RDCU_EHCI_U8)(7UL + 2UL * ((ports + 1UL + 7UL) / 8UL));
    Out[5] = 0x29;
    Out[6] = (RDCU_EHCI_U8)ports;
    DoorPut16(Out, 7, chars & 0xFFFFUL);
    Out[9] = (RDCU_EHCI_U8)(((D != 0) ? D->PowerGood : 0) & 0xFFUL);
    Out[10] = (RDCU_EHCI_U8)(((D != 0) ? D->Current : 0) & 0xFFUL);
    Out[75] = (RDCU_EHCI_U8)(BusPowered ? 1 : 0);
    *Info = RDCU_EHCI_NODE_INFO_BYTES;
    return RDCU_EHCI_ST_SUCCESS;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciConnInfo(RDCU_EHCI_U8 *Buf, RDCU_EHCI_U32 InLen, RDCU_EHCI_U32 OutLen,
                               int Ex, const RDCU_EHCI_CONN *C, RDCU_EHCI_U32 *Info)
{
    RDCU_EHCI_U32 room;
    RDCU_EHCI_U32 n;
    RDCU_EHCI_U32 i;
    RDCU_EHCI_U32 j;
    RDCU_EHCI_U32 at;
    int connected;

    *Info = 0;
    if (Buf == 0 || InLen < 4 || OutLen < RDCU_EHCI_CONN_INFO_BYTES) {
        return RDCU_EHCI_ST_BUFFER_TOO_SMALL;
    }
    connected = (C->Status == RDCU_EHCI_CONN_CONNECTED);
    /* ConnectionIndex, the request's, stays; the rest is the answer's. */
    for (i = 4; i < RDCU_EHCI_CONN_INFO_BYTES; i++) {
        Buf[i] = 0;
    }
    for (i = 0; i < 18; i++) {
        Buf[4 + i] = C->DevDesc[i];
    }
    Buf[22] = (RDCU_EHCI_U8)(C->ConfigValue & 0xFFUL);
    if (Ex) {
        /* usb200.h's USB_DEVICE_SPEED; a port with no device has no
           speed, which reads as 0 as usbhub leaves it. */
        if (!connected || C->Speed == RDCU_EHCI_SPD_LOW) {
            Buf[23] = 0;
        } else if (C->Speed == RDCU_EHCI_SPD_FULL) {
            Buf[23] = 1;
        } else {
            Buf[23] = 2;
        }
    } else {
        Buf[23] = (RDCU_EHCI_U8)((connected && C->Speed == RDCU_EHCI_SPD_LOW) ? 1 : 0);
    }
    Buf[24] = (RDCU_EHCI_U8)(C->IsHub ? 1 : 0);
    DoorPut16(Buf, 25, C->Address & 0xFFFFUL);
    /* The device's count however few records fit, so the caller can size
       its next request (section 5.2). */
    DoorPut32(Buf, 27, C->Pipes);
    DoorPut32(Buf, 31, C->Status);
    room = (OutLen - RDCU_EHCI_CONN_INFO_BYTES) / RDCU_EHCI_PIPE_INFO_BYTES;
    n = C->Pipes;
    if (n > RDCU_EHCI_CONN_PIPES) {
        n = RDCU_EHCI_CONN_PIPES;
    }
    if (n > room) {
        n = room;
    }
    for (i = 0; i < n; i++) {
        at = RDCU_EHCI_CONN_INFO_BYTES + i * RDCU_EHCI_PIPE_INFO_BYTES;
        for (j = 0; j < 7; j++) {
            Buf[at + j] = C->Pipe[i][j];
        }
        DoorPut32(Buf, at + 7, 0);      /* ScheduleOffset */
    }
    *Info = RDCU_EHCI_CONN_INFO_BYTES + n * RDCU_EHCI_PIPE_INFO_BYTES;
    return RDCU_EHCI_ST_SUCCESS;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciDoorPort(const RDCU_EHCI_U8 *Buf, RDCU_EHCI_U32 InLen)
{
    if (Buf == 0 || InLen < 4) {
        return 0;
    }
    return DoorGet32(Buf, 0);
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciConnAttr(RDCU_EHCI_U8 *Buf, RDCU_EHCI_U32 InLen, RDCU_EHCI_U32 OutLen,
                               RDCU_EHCI_U32 Status, RDCU_EHCI_U32 *Info)
{
    *Info = 0;
    if (Buf == 0 || InLen < 4 || OutLen < RDCU_EHCI_CONN_ATTR_BYTES) {
        return RDCU_EHCI_ST_BUFFER_TOO_SMALL;
    }
    DoorPut32(Buf, 4, Status);
    DoorPut32(Buf, 8, 0);               /* PortAttributes */
    *Info = RDCU_EHCI_CONN_ATTR_BYTES;
    return RDCU_EHCI_ST_SUCCESS;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciHubCaps(int Root, RDCU_EHCI_U32 Speed)
{
    if (Root == RDCU_EHCI_ROOT_USB1) {
        return 0;
    }
    return (Root != RDCU_EHCI_ROOT_NONE || Speed == RDCU_EHCI_SPD_HIGH) ? 1UL : 0UL;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciHubCapsEx(int Root, RDCU_EHCI_U32 Speed, int MttCapable, int MttOn)
{
    RDCU_EHCI_U32 flags;

    if (Root == RDCU_EHCI_ROOT_USB1) {
        /* a UHCI's or an OHCI's root hub: root alone, no high speed */
        return 0x10UL;
    }
    if (Root != RDCU_EHCI_ROOT_NONE) {
        /* The EHCI root hub has no TT: its full- and low-speed devices go
           to the companions (record 0015, section 5). */
        return 0x13UL;
    }
    flags = 0;
    if (Speed == RDCU_EHCI_SPD_HIGH) {
        flags = 0x3UL;
        if (MttCapable) {
            flags |= 0x4UL;
            /* on only where the core selected the multiple-TT setting
               (RdcUsbHubMultiTt; rdc-usb-core record 0046) */
            if (MttOn) {
                flags |= 0x8UL;
            }
        }
    }
    return flags;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciDoorUlong(RDCU_EHCI_U8 *Out, RDCU_EHCI_U32 OutLen, RDCU_EHCI_U32 V,
                                RDCU_EHCI_U32 *Info)
{
    *Info = 0;
    if (Out == 0 || OutLen < 4) {
        return RDCU_EHCI_ST_BUFFER_TOO_SMALL;
    }
    DoorPut32(Out, 0, V);
    *Info = 4;
    return RDCU_EHCI_ST_SUCCESS;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciDescPlan(const RDCU_EHCI_U8 *Buf, RDCU_EHCI_U32 InLen, RDCU_EHCI_U32 OutLen,
                               RDCU_EHCI_DPLAN *P)
{
    P->Port = 0;
    P->Value = 0;
    P->Index = 0;
    P->Length = 0;
    if (Buf == 0 || InLen < RDCU_EHCI_DESC_REQ_BYTES || OutLen < RDCU_EHCI_DESC_REQ_BYTES) {
        return RDCU_EHCI_ST_BUFFER_TOO_SMALL;
    }
    P->Port = DoorGet32(Buf, 0);
    P->Value = (RDCU_EHCI_U32)Buf[6] | ((RDCU_EHCI_U32)Buf[7] << 8);
    P->Index = (RDCU_EHCI_U32)Buf[8] | ((RDCU_EHCI_U32)Buf[9] << 8);
    P->Length = (RDCU_EHCI_U32)Buf[10] | ((RDCU_EHCI_U32)Buf[11] << 8);
    /* usbhub refuses a wLength the output cannot hold after the request
       rather than shortening it (section 6.5). */
    if (P->Length > OutLen - RDCU_EHCI_DESC_REQ_BYTES) {
        P->Length = 0;
        return RDCU_EHCI_ST_BUFFER_TOO_SMALL;
    }
    return RDCU_EHCI_ST_SUCCESS;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciDescRoute(RDCU_EHCI_U32 Value, RDCU_EHCI_U32 ConfigIndex, RDCU_EHCI_U32 Has)
{
    if ((Has & RDCU_EHCI_DHAS_DEVICE) == 0) {
        return RDCU_EHCI_DSRC_NONE;
    }
    if (Value == 0x0100UL) {
        return RDCU_EHCI_DSRC_DEVDESC;
    }
    /* Only the chosen index is the copy: the readers ask for the device's
       own descriptors, and any other index is the device's to give
       (section 6.1). */
    if ((Value >> 8) == 2UL && (Value & 0xFFUL) == ConfigIndex &&
        (Has & RDCU_EHCI_DHAS_CONFIG) != 0) {
        return RDCU_EHCI_DSRC_CONFIG;
    }
    if ((Has & RDCU_EHCI_DHAS_HUB) != 0) {
        return RDCU_EHCI_DSRC_HUB;
    }
    if ((Has & RDCU_EHCI_DHAS_FUNC) != 0) {
        return RDCU_EHCI_DSRC_FUNC;
    }
    return RDCU_EHCI_DSRC_GONE;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciDescInfo(const RDCU_EHCI_DPLAN *P, RDCU_EHCI_U32 Received)
{
    return RDCU_EHCI_DESC_REQ_BYTES + ((Received < P->Length) ? Received : P->Length);
}

/* IRQL: any; the caller holds both spin locks or has not yet published
   the context. */
void RdcuEhciFwdInit(RDCU_EHCI_FWD *F)
{
    F->State = RDCU_EHCI_FWD_BUILDING;
    F->CancelPending = 0;
    F->Routine = 1;
    /* The inner request's, the outer request's owner's and the
       submitter's: the submitter's keeps the context through a completion
       that runs inside the submission (section 6.3). */
    F->Refs = 3;
    F->Linked = 1;
}

/* IRQL: any; the caller holds the cancel spin lock. */
void RdcuEhciFwdSubmitting(RDCU_EHCI_FWD *F)
{
    if (F->State == RDCU_EHCI_FWD_BUILDING) {
        F->State = RDCU_EHCI_FWD_SUBMITTING;
    }
}

/* IRQL: any; the caller holds the cancel spin lock. */
RDCU_EHCI_U32 RdcuEhciFwdSubmitDone(RDCU_EHCI_FWD *F)
{
    /* A completion inside the submission already moved it to Completed;
       moving it back would let a later cancel touch a finished IRP. */
    if (F->State != RDCU_EHCI_FWD_COMPLETED) {
        F->State = RDCU_EHCI_FWD_SUBMITTED;
    }
    if (F->CancelPending && F->State == RDCU_EHCI_FWD_SUBMITTED) {
        F->CancelPending = 0;
        return RDCU_EHCI_FWDC_NOW;
    }
    return RDCU_EHCI_FWDC_NONE;
}

/* IRQL: any; the caller holds the cancel spin lock. */
RDCU_EHCI_U32 RdcuEhciFwdAskCancel(RDCU_EHCI_FWD *F)
{
    switch (F->State) {
    case RDCU_EHCI_FWD_COMPLETED:
        return RDCU_EHCI_FWDC_NONE;
    case RDCU_EHCI_FWD_SUBMITTED:
        return RDCU_EHCI_FWDC_NOW;
    default:
        /* Before Submitted usbdi.c may not have set its own cancel routine
           on the inner request, and an IoCancelIrp then would be lost. */
        F->CancelPending = 1;
        return RDCU_EHCI_FWDC_DEFER;
    }
}

/* IRQL: any; the caller holds the cancel spin lock. */
int RdcuEhciFwdTakeOuter(RDCU_EHCI_FWD *F)
{
    if (F->Routine) {
        F->Routine = 0;
        return 1;
    }
    return 0;
}

/* IRQL: any; the caller holds the cancel spin lock. */
void RdcuEhciFwdCancelRoutine(RDCU_EHCI_FWD *F)
{
    F->Routine = 0;
}

/* IRQL: any; the caller holds the cancel spin lock. */
int RdcuEhciFwdInnerDone(RDCU_EHCI_FWD *F)
{
    F->State = RDCU_EHCI_FWD_COMPLETED;
    return RdcuEhciFwdTakeOuter(F);
}

/* IRQL: any; the caller holds the cancel spin lock. */
int RdcuEhciFwdBuildFailed(RDCU_EHCI_FWD *F)
{
    F->State = RDCU_EHCI_FWD_COMPLETED;
    return RdcuEhciFwdTakeOuter(F);
}

/* IRQL: any; the caller holds the controller's list spin lock. */
int RdcuEhciFwdRef(RDCU_EHCI_FWD *F)
{
    if (F->Linked && F->Refs > 0) {
        F->Refs++;
        return 1;
    }
    return 0;
}

/* IRQL: any; the caller holds the controller's list spin lock. */
int RdcuEhciFwdDrop(RDCU_EHCI_FWD *F)
{
    if (F->Refs == 0) {
        return 0;
    }
    F->Refs--;
    if (F->Refs == 0) {
        /* Unlinked in the same hold of the lock, so no walker can find a
           context whose count is zero (section 6.3, "The last release"). */
        F->Linked = 0;
        return 1;
    }
    return 0;
}

/* IRQL: any; the caller holds the FDO's list spin lock or has not yet
   published the FDO. */
void RdcuEhciGateInit(RDCU_EHCI_GATE *G)
{
    G->Open = 0;
    G->Count = 0;
}

/* IRQL: any; the caller holds the FDO's list spin lock. */
void RdcuEhciGateOpen(RDCU_EHCI_GATE *G)
{
    G->Open = 1;
}

/* IRQL: any; the caller holds the FDO's list spin lock. */
RDCU_EHCI_U32 RdcuEhciGateEnter(RDCU_EHCI_GATE *G)
{
    if (!G->Open) {
        return RDCU_EHCI_ST_NOT_CONNECTED;
    }
    G->Count++;
    return RDCU_EHCI_ST_SUCCESS;
}

/* IRQL: any; the caller holds the FDO's list spin lock. */
int RdcuEhciGateLeave(RDCU_EHCI_GATE *G)
{
    if (G->Count == 0) {
        return 0;
    }
    G->Count--;
    /* While the door is open nobody waits: the event is the remove's. */
    return (G->Count == 0 && !G->Open) ? 1 : 0;
}

/* IRQL: any; the caller holds the FDO's list spin lock. */
int RdcuEhciGateClose(RDCU_EHCI_GATE *G)
{
    G->Open = 0;
    return (G->Count == 0) ? 1 : 0;
}

/* IRQL: any; the caller holds the FDO's list spin lock. */
RDCU_EHCI_U32 RdcuEhciGateLink(const RDCU_EHCI_GATE *G, const RDCU_EHCI_GATE *Recv, int FileMarked)
{
    /* The closed doors first: each remove completes what it can take
       STATUS_DEVICE_NOT_CONNECTED, and a request it never saw answers the
       same. */
    if (!G->Open || (Recv != 0 && !Recv->Open)) {
        return RDCU_EHCI_ST_NOT_CONNECTED;
    }
    if (FileMarked) {
        return RDCU_EHCI_ST_CANCELLED;
    }
    return RDCU_EHCI_ST_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* The host of the host contract                                        */
/* ------------------------------------------------------------------ */

/* The row of RDCU_EHCI_SETTING_NAMES of each entry of the contract's
   table, -1 for none, and each entry's default (rdcu_ehci_pure.h). */
static const int StartRow[RDCU_EHCI_SET_COUNT] = { -1, 5, 0, 4, 3, 1, -1, -1, -1, -1, -1, -1, 9 };
static const RDCU_EHCI_U32 StartDefault[RDCU_EHCI_SET_COUNT] = {
    5000UL, 0, 2UL, 0, 1UL, 1UL, RDCU_EHCI_SMBUS_UNKNOWN, 255UL, 0,
    RDCU_EHCI_ISO_QUEUE_MS_DEFAULT, RDCU_EHCI_PACKET_ALIGN_DEFAULT,
    RDCU_EHCI_DOORBELL_READBACK_DEFAULT, RDCU_EHCI_ISO_BEFORE_INTERRUPT_DEFAULT
};

/* IRQL: any. */
void RdcuEhciStartSettings(const RDCU_EHCI_U32 *Values, const RDCU_EHCI_U8 *Present,
                           RDCU_EHCI_U32 Smbus, RDCU_EHCI_U32 *Out, RDCU_EHCI_U8 *State)
{
    int i;

    for (i = 0; i < RDCU_EHCI_SET_COUNT; i++) {
        int row = StartRow[i];

        Out[i] = StartDefault[i];
        State[i] = RDCU_EHCI_SET_ABSENT;
        if (row >= 0 && Present[row] != 0) {
            Out[i] = Values[row];
            State[i] = RDCU_EHCI_SET_FOUND;
        }
        if (row == RDCU_EHCI_ROW_LOG) {
            /* the level's UsbDebugLevel, the default level's where absent,
               so found either way (design record 0064, section 9.3) */
            Out[i] = RdcuEhciDebugLevel(Values[row], Present[row]);
            State[i] = RDCU_EHCI_SET_FOUND;
        }
    }
    if (Smbus <= 0xFFUL) {
        Out[RDCU_EHCI_SET_SMBUS] = Smbus;
        State[RDCU_EHCI_SET_SMBUS] = RDCU_EHCI_SET_FOUND;
    }
}

/* IRQL: any. */
int RdcuEhciTypeDisabled(RDCU_EHCI_U32 Type, RDCU_EHCI_U32 Disable)
{
    switch (Type) {
    case RDCU_EHCI_HC_UHCI:
        return (Disable & 1UL) != 0;
    case RDCU_EHCI_HC_OHCI:
        return (Disable & 2UL) != 0;
    case RDCU_EHCI_HC_EHCI:
        return (Disable & 4UL) != 0;
    default:
        return 0;
    }
}

/* IRQL: any. */
int RdcuEhciStringAscii(const RDCU_EHCI_U8 *Desc, RDCU_EHCI_U32 Got, char *Out, RDCU_EHCI_U32 Size)
{
    RDCU_EHCI_U32 i;
    RDCU_EHCI_U32 n = 0;

    if (Size == 0) {
        return 0;
    }
    Out[0] = 0;
    if (Desc == 0 || Got < 4 || Desc[1] != 0x03 || Desc[0] < 4) {
        return 0;
    }
    if (Got > Desc[0]) {
        Got = Desc[0];
    }
    for (i = 2; i + 1 < Got && n + 1 < Size; i += 2) {
        RDCU_EHCI_U32 ch = (RDCU_EHCI_U32)Desc[i] | ((RDCU_EHCI_U32)Desc[i + 1] << 8);

        if (ch == 0) {
            break;
        }
        if (n == 0 && (ch == 0x20UL || ch == 0x09UL)) {
            continue;
        }
        if (ch == 0x2122UL) {
            ch = 0x99UL;
        } else if (ch == 0x2013UL || ch == 0x2014UL) {
            ch = 0x2DUL;
        } else if (ch == 0x2018UL || ch == 0x2019UL) {
            ch = 0x27UL;
        }
        Out[n++] = (char)(((ch >= 32 && ch < 127) || (ch >= 0xA0UL && ch <= 0xFFUL) || ch == 0x99UL) ? ch : 0x3FUL);
    }
    while (n > 0 && Out[n - 1] == ' ') {
        n--;
    }
    Out[n] = 0;
    return 1;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciLangPick(const RDCU_EHCI_U8 *Desc, RDCU_EHCI_U32 Got, int Ok)
{
    RDCU_EHCI_U32 lang = 0x0409UL;
    RDCU_EHCI_U32 i;

    if (!Ok || Got < 4) {
        return lang;
    }
    lang = (RDCU_EHCI_U32)Desc[2] | ((RDCU_EHCI_U32)Desc[3] << 8);
    for (i = 2; i + 1 < Got && i + 1 < Desc[0]; i += 2) {
        if (((RDCU_EHCI_U32)Desc[i] | ((RDCU_EHCI_U32)Desc[i + 1] << 8)) == 0x0409UL) {
            lang = 0x0409UL;
        }
    }
    return lang;
}

/* IRQL: any. */
RDCU_EHCI_U8 RdcuEhciSpeedSeam(RDCU_EHCI_U32 Speed)
{
    switch (Speed) {
    case 0:
        return RDCU_EHCI_SEAM_LOW;
    case 2:
        return RDCU_EHCI_SEAM_HIGH;
    case 3:
    case 4:
        return RDCU_EHCI_SEAM_SUPER;
    default:
        return RDCU_EHCI_SEAM_FULL;
    }
}

/* IRQL: any. */
int RdcuEhciSeamStatus(long Status, int Kept)
{
    if (Status <= 0 && Status >= -9) {
        return (int)Status;
    }
    if (Status == -16) {
        return RDCU_EHCI_R_LOST;
    }
    if (Status == -13) {
        return Kept ? RDCU_EHCI_R_DMAKEPT : RDCU_EHCI_R_IO;
    }
    if (Status == -10 || Status == -11) {
        return RDCU_EHCI_R_BUSY;
    }
    return RDCU_EHCI_R_IO;
}

/* IRQL: any. */
RDCU_EHCI_U32 RdcuEhciXportFlags(RDCU_EHCI_U32 ForceBulkOnly, RDCU_EHCI_U32 BulkOnlyOwnId)
{
    RDCU_EHCI_U32 flags = 0;

    if (ForceBulkOnly != 0) {
        flags |= XHCI_XPORT_F_FORCE_BOT;
    }
    if (BulkOnlyOwnId != 0) {
        flags |= XHCI_XPORT_F_BOT_OWN_ID;
    }
    return flags;
}

/* The answer of a function whose ids are the ordinary ones, as
   XhciXportChoose leaves it before it decides. IRQL: any. */
static void XportNone(XHCI_XPORT *X)
{
    X->Transport = XHCI_XPORT_NONE;
    X->Why = XHCI_XPORT_WHY_NOT_UAS;
    X->Class = 0;
    X->SubClass = 0;
    X->Protocol = 0;
    X->Alternate = 0;
    X->ShortHardwareId = 1;
    X->OwnId = 0;
}

/* IRQL: any. */
void RdcuEhciXportDecide(const RDCU_EHCI_U8 *DevDesc, const RDCU_EHCI_U8 *Cfg, RDCU_EHCI_U32 CfgLen,
                         int Whole, RDCU_EHCI_U32 First, RDCU_EHCI_U32 IfCount, RDCU_EHCI_U32 IadOffset,
                         RDCU_EHCI_U32 Flags, struct _XHCI_XPORT *Out)
{
    ULONG iface = 0;

    XportNone(Out);
    if (DevDesc == 0 || Cfg == 0) {
        return;
    }
    if (!Whole) {
        if (IfCount != 1 || IadOffset != 0) {
            return;
        }
        iface = First;
    } else if (DevDesc[4] != 0 || !XhciXportSingleInterface(Cfg, CfgLen, &iface)) {
        return;
    }
    if (XhciXportChoose(Cfg, CfgLen, iface, Flags & (XHCI_XPORT_F_FORCE_BOT | XHCI_XPORT_F_BOT_OWN_ID),
                        Out) != XHCI_XPORT_OK) {
        XportNone(Out);
    }
}

/* IRQL: any; no lock held. */
RDCU_EHCI_U32 RdcuEhciFitHigh(const RDCU_EHCI_U8 *Cfg, RDCU_EHCI_U32 Len, RDCU_EHCI_U8 *Out,
                              RDCU_EHCI_U32 Cap)
{
    RDCU_EHCI_U32 at;
    RDCU_EHCI_U32 n;
    RDCU_EHCI_U32 change = 0;

    if (Cfg == 0 || Out == 0 || Len < 9 || Cap < Len || Cfg[0] < 9 || Cfg[1] != 0x02 ||
        ((RDCU_EHCI_U32)Cfg[2] | ((RDCU_EHCI_U32)Cfg[3] << 8)) != Len || Cfg[0] > Len) {
        return 0;
    }
    /* sound first, and whether anything is to be fitted, before Out is
       written */
    for (at = Cfg[0]; at < Len; at += Cfg[at]) {
        if (Len - at < 2 || Cfg[at] < 2 || Cfg[at] > Len - at) {
            return 0;
        }
        if (Cfg[at + 1] == RDCU_EHCI_DT_SS_COMPANION || Cfg[at + 1] == RDCU_EHCI_DT_SSP_ISO_COMP ||
            (Cfg[at + 1] == 0x05 && Cfg[at] >= 7 && (Cfg[at + 3] & 3) == 2 &&
             ((RDCU_EHCI_U32)Cfg[at + 4] | ((RDCU_EHCI_U32)Cfg[at + 5] << 8)) > RDCU_EHCI_HS_BULK_MAX)) {
            change = 1;
        }
    }
    if (!change) {
        return 0;
    }
    for (n = 0; n < Cfg[0]; n++) {
        Out[n] = Cfg[n];
    }
    for (at = Cfg[0]; at < Len; at += Cfg[at]) {
        RDCU_EHCI_U32 i;
        RDCU_EHCI_U32 from = n;

        if (Cfg[at + 1] == RDCU_EHCI_DT_SS_COMPANION || Cfg[at + 1] == RDCU_EHCI_DT_SSP_ISO_COMP) {
            continue;
        }
        for (i = 0; i < Cfg[at]; i++) {
            Out[n++] = Cfg[at + i];
        }
        if (Cfg[at + 1] == 0x05 && Cfg[at] >= 7 && (Cfg[at + 3] & 3) == 2 &&
            ((RDCU_EHCI_U32)Cfg[at + 4] | ((RDCU_EHCI_U32)Cfg[at + 5] << 8)) > RDCU_EHCI_HS_BULK_MAX) {
            Out[from + 4] = (RDCU_EHCI_U8)(RDCU_EHCI_HS_BULK_MAX & 0xFF);
            Out[from + 5] = (RDCU_EHCI_U8)(RDCU_EHCI_HS_BULK_MAX >> 8);
        }
    }
    Out[2] = (RDCU_EHCI_U8)(n & 0xFF);
    Out[3] = (RDCU_EHCI_U8)(n >> 8);
    return n;
}
