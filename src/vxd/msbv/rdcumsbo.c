/*
 * rdcumsbo.c - RDCUMSBV.VXD's -Own build (design record 0049, section 13.3,
 * question 1141 (a); the -Own leg of scripts\build-msbv-own.ps1, off by
 * default so that the probe build of rdcumsbv.c stays as it is): at
 * Device_Init, after the probe's scan, the body here takes the controllers
 * whose devnode's installed driver is rdcuxhci.sys or rdcuehci.sys, starts
 * each through the cores polled, enumerates within a bound, and logs every
 * device and, for each Bulk-Only mass storage interface, its unit's
 * capacity and the BPBs of its FAT partitions. No INT 13h serving and no
 * hand-over yet (later steps): the controllers are kept for the session in
 * this build, and the probe's hook still passes every call to the BIOS.
 *
 * Written new for VMM; the storage class's row, its slot layer's hooks and
 * the capacity and BPB reads follow rdc-usb-dos's body (rdcustor.c) and the
 * slot layer (rdcumssc.h), which were read, not copied.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcumsbh.h"
#include "rdcumsbq.h"
#include "rdcuclcb.h"
#include "rdcuclac.h"
#include "rdcumssc.h"
#include "rdcumssg.h"
#include "rdcuclut.h"
#include "rdcumsbp.h"
#include "rdcumsbs.h"

/* the compiler's port intrinsics (no C library is linked) */
unsigned long __cdecl _inpd(unsigned short Port);
unsigned long __cdecl _outpd(unsigned short Port, unsigned long Value);
#pragma intrinsic(_inpd, _outpd)

/* ------------------------------------------------------------------ */
/* The ownership (question 1141 (a))                                  */
/* ------------------------------------------------------------------ */

/* VMM.H service ordinals and VMMREG.H signatures: cdecl arguments,
   status in EAX. Keys are closed on every path; no registry writes. */
static unsigned long BhRegOpen(unsigned long Parent, const char *Name, unsigned long *Key)
{
    unsigned long r;
    _asm {
        push Key
        push Name
        push Parent
        int 20h
        _emit 0x48
        _emit 0x01
        _emit 0x01
        _emit 0x00
        add esp, 12
        mov r, eax
    }
    return r;
}

static void BhRegClose(unsigned long Key)
{
    _asm {
        push Key
        int 20h
        _emit 0x49
        _emit 0x01
        _emit 0x01
        _emit 0x00
        add esp, 4
    }
}

static unsigned long BhRegEnum(unsigned long Key, unsigned long Index, char *Name, unsigned long Room)
{
    unsigned long r;
    _asm {
        push Room
        push Name
        push Index
        push Key
        int 20h
        _emit 0x4C
        _emit 0x01
        _emit 0x01
        _emit 0x00
        add esp, 16
        mov r, eax
    }
    return r;
}

static int BhRegText(unsigned long Key, const char *Name, char *Value, unsigned long Room)
{
    unsigned long r, regType = 0, bytes = Room, i;
    _asm {
        lea eax, bytes
        push eax
        push Value
        lea eax, regType
        push eax
        push 0
        push Name
        push Key
        int 20h
        _emit 0x51
        _emit 0x01
        _emit 0x01
        _emit 0x00
        add esp, 24
        mov r, eax
    }
    if (r != 0 || regType != 1 || bytes < 2 || bytes > Room || Value[bytes - 1] != '\0') return 0;
    for (i = 0; i + 1 < bytes; i++) if (Value[i] == '\0') return 0;
    return 1;
}

static unsigned long BhCfg(unsigned long Bdf, unsigned long Off)
{
    unsigned long value;
    RdcuMsBhEnter();
    (void)_outpd(0xCF8, RdcuMsBqPciAddr(Bdf >> 8, (Bdf >> 3) & 31, Bdf & 7, Off));
    value = _inpd(0xCFC);
    RdcuMsBhLeave();
    return value;
}

/* Native PCI instances contain devfn bytes from the leaf back to the root,
   followed by the root's 00. Find every parent through the bridge's primary
   and secondary bus registers; an ambiguous or incomplete path is refused. */
static int BhNative(unsigned long Bdf, char *Path)
{
    static const char hex[] = "0123456789abcdef";
    unsigned long bus = Bdf >> 8, n = 0, depth;
    for (depth = 0; depth < 16; depth++) {
        unsigned long b, slot, parent = 0, matches = 0;
        Path[n++] = hex[(Bdf >> 4) & 15];
        Path[n++] = hex[Bdf & 15];
        if (bus == 0) {
            Path[n++] = '0'; Path[n++] = '0'; Path[n] = '\0';
            return 1;
        }
        for (b = 0; b < 256; b++) for (slot = 0; slot < 256; slot++) {
            unsigned long at = (b << 8) | slot, buses;
            if ((BhCfg(at, 0) & 0xFFFF) == 0xFFFF || (BhCfg(at, 8) >> 16) != 0x0604) continue;
            buses = BhCfg(at, 0x18);
            if (((buses >> 8) & 255) == bus && (buses & 255) == b && b != bus) {
                parent = at; matches++;
            }
        }
        if (matches != 1) return 0;
        Bdf = parent; bus = parent >> 8;
    }
    return 0;
}

static int BhOwn(RDCU_U32 Bdf)
{
    unsigned long pci, hardware, node, cls, i, j, id = BhCfg(Bdf, 0), matches = 0;
    int ours = 0, conflict = 0;
    char hardwareName[256], instance[256], driver[256], path[320], image[256], native[36];
    char expected[22] = "VEN_0000&DEV_0000";
    static const char hex[] = "0123456789abcdef";
    if (!BhNative(Bdf, native)) native[0] = '\0';
    for (i = 0; i < 4; i++) {
        expected[4 + i] = hex[(id >> ((3 - i) * 4)) & 15];
        expected[13 + i] = hex[(id >> (16 + (3 - i) * 4)) & 15];
    }
    if (BhRegOpen(0x80000002UL, "Enum\\PCI", &pci) != 0) return 0;
    for (i = 0; BhRegEnum(pci, i, hardwareName, sizeof(hardwareName)) == 0; i++) {
        unsigned long k;
        for (k = 0; k < 17; k++) {
            char c = hardwareName[k];
            if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
            if (c != expected[k] && !(expected[k] >= 'A' && expected[k] <= 'Z' && c == expected[k] + 'a' - 'A')) break;
        }
        if (k != 17 || (hardwareName[k] != '\0' && hardwareName[k] != '&')) continue;
        if (BhRegOpen(pci, hardwareName, &hardware) != 0) continue;
        for (j = 0; BhRegEnum(hardware, j, instance, sizeof(instance)) == 0; j++) {
            int found = 0;
            if (!RdcuMsBqLocation(instance, Bdf, native[0] ? native : 0)) continue;
            matches++;
            if (BhRegOpen(hardware, instance, &node) == 0) {
                if (BhRegText(node, "Driver", driver, sizeof(driver)) &&
                    RdcuMsBqClassKey(driver, sizeof(driver), path, sizeof(path)) &&
                    BhRegOpen(0x80000002UL, path, &cls) == 0) {
                    if (BhRegText(cls, "NTMPDriver", image, sizeof(image))) {
                        unsigned long len = 0;
                        while (image[len]) len++;
                        found = len >= 4 && image[len - 4] == '.' &&
                            (image[len - 3] == 's' || image[len - 3] == 'S') &&
                            (image[len - 2] == 'y' || image[len - 2] == 'Y') &&
                            (image[len - 1] == 's' || image[len - 1] == 'S') && RdcuMsBqOwn(image, len);
                        RdcuMsBhLog(path); RdcuMsBhLog(image);
                    }
                    BhRegClose(cls);
                }
                BhRegClose(node);
            }
            if (!found) conflict = 1;
            ours |= found;
        }
        BhRegClose(hardware);
    }
    BhRegClose(pci);
    return matches != 0 && ours && !conflict;
}

/* ------------------------------------------------------------------ */
/* The scan and the start                                              */
/* ------------------------------------------------------------------ */

static void BhLogHex(const char *Key, RDCU_U32 V, RDCU_U32 Digits)
{
    static const char Hex[] = "0123456789abcdef";
    char line[96];
    RDCU_U32 i = 0, k;

    while (*Key != '\0' && i < sizeof(line) - 1) {
        line[i++] = *Key++;
    }
    if (i < sizeof(line)) {
        line[i++] = '=';
    }
    for (k = 0; k < Digits && i < sizeof(line) - 1; k++) {
        line[i++] = Hex[(V >> ((Digits - 1 - k) * 4)) & 0xF];
    }
    line[i] = '\0';
    RdcuMsBhLog(line);
}

static void BhLogDec(const char *Key, RDCU_U32 V)
{
    char line[96];
    char tmp[12];
    RDCU_U32 i = 0, n = 0;

    while (*Key != '\0' && i < sizeof(line) - 1) {
        line[i++] = *Key++;
    }
    if (i < sizeof(line)) {
        line[i++] = '=';
    }
    if (V == 0) {
        tmp[n++] = '0';
    }
    while (V != 0 && n < sizeof(tmp) - 1) {
        tmp[n++] = (char)('0' + (V % 10));
        V /= 10;
    }
    while (n != 0 && i < sizeof(line) - 1) {
        line[i++] = tmp[--n];
    }
    line[i] = '\0';
    RdcuMsBhLog(line);
}

/* One controller found on the bus: its PCI class names its type. */
static void BhFound(RDCU_U32 Bdf, RDCU_U32 Class, RDCU_U32 Ven, RDCU_U32 Dev)
{
    struct RdcuHost *h;

    BhLogHex("rdcumsbv: usb controller bdf", Bdf, 6);
    BhLogHex("  class", Class, 6);
    BhLogHex("  vendor", Ven, 4);
    BhLogHex("  device", Dev, 4);
    if (RdcuMsBhN >= RDCUMS_BH_HCS) {
        RdcuMsBhLog("  not taken: the host's table is full");
        return;
    }
    if (Class != RDCU_PCI_CLASS_UHCI && Class != RDCU_PCI_CLASS_OHCI &&
        Class != RDCU_PCI_CLASS_EHCI && Class != RDCU_PCI_CLASS_XHCI) {
        RdcuMsBhLog("  not taken: unsupported USB programming interface");
        return;
    }
    h = &RdcuMsBhHcs[RdcuMsBhN];
    h->magic = RDCUMS_BH_MAGIC;
    h->bdf = Bdf;
    h->id.Vendor = Ven;
    h->id.Device = Dev;
    h->id.Class = Class;
    h->id.Revision = BhCfg(Bdf, 8) & 255;
    h->type = Class == RDCU_PCI_CLASS_UHCI ? RDCUMS_BH_UHCI :
              Class == RDCU_PCI_CLASS_OHCI ? RDCUMS_BH_OHCI :
              Class == RDCU_PCI_CLASS_EHCI ? RDCUMS_BH_EHCI : RDCUMS_BH_XHCI;
    h->state = BhOwn(Bdf) ? RDCUMS_BH_FOUND : RDCUMS_BH_FAILED;
    RdcuMsBhN++;
    RdcuMsBhLog(h->state == RDCUMS_BH_FOUND ? "  ours" : "  not taken: the driver key is not ours or not read");
}

/* The PCI bus, scanned for USB controllers by their class code (0Ch, 03h,
   and a programming interface of UHCI, OHCI, EHCI or xHCI). */
void RdcuMsOwnScan(void)
{
    RDCU_U32 b, d, f;

    for (b = 0; b < 256; b++) {
        for (d = 0; d < 32; d++) {
            RDCU_U32 vendor = 0;

            vendor = BhCfg((b << 8) | (d << 3), 0);
            if ((vendor & 0xFFFFUL) == 0xFFFFUL) {
                continue;
            }
            for (f = 0; f < 8; f++) {
                RDCU_U32 cls, dev;

                dev = BhCfg((b << 8) | (d << 3) | f, 0);
                if ((dev & 0xFFFFUL) == 0xFFFFUL) {
                    continue;
                }
                cls = BhCfg((b << 8) | (d << 3) | f, 8) >> 8;
                if ((cls & 0xFFFF00UL) != 0x0C0300UL) {
                    continue;
                }
                BhFound((b << 8) | (d << 3) | f, cls,
                        dev & 0xFFFFUL, dev >> 16);
            }
        }
    }
    BhLogDec("rdcumsbv: usb controllers found", RdcuMsBhN);
}

/* An EHCI and its same-slot companions are one ownership group. If any
   companion lacks a positive installed-driver reading, leave the entire
   group alone. No Windows-owned companion is silently taken. */
static void BhGroups(void)
{
    unsigned long i, j, f;
    for (i = 0; i < RdcuMsBhN; i++) {
        struct RdcuHost *h = &RdcuMsBhHcs[i];
        int all = h->state == RDCUMS_BH_FOUND;
        if (h->type != RDCUMS_BH_EHCI) continue;
        for (f = 0; f < 8; f++) {
            unsigned long bdf = (h->bdf & ~7UL) | f, cls;
            if ((BhCfg(bdf, 0) & 65535) == 65535) continue;
            cls = BhCfg(bdf, 8) >> 8;
            if (cls != RDCU_PCI_CLASS_UHCI && cls != RDCU_PCI_CLASS_OHCI) continue;
            for (j = 0; j < RdcuMsBhN; j++) if (RdcuMsBhHcs[j].bdf == bdf) break;
            if (j == RdcuMsBhN || RdcuMsBhHcs[j].state != RDCUMS_BH_FOUND) all = 0;
        }
        if (!all) for (j = 0; j < RdcuMsBhN; j++) {
            struct RdcuHost *c = &RdcuMsBhHcs[j];
            if ((c->bdf & ~7UL) == (h->bdf & ~7UL) && c->type != RDCUMS_BH_XHCI) {
                c->state = RDCUMS_BH_FAILED;
                BhLogHex("rdcumsbv: group refused bdf", c->bdf, 4);
                RdcuMsBhLog("  not taken: EHCI group not positively ours in full");
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* The slot layer's host hooks                                         */
/* ------------------------------------------------------------------ */

static RDCU_U32 BhQueueLock;

void *RdcuMsSlLock(void)
{
    RdcuMsBhEnter();
    BhQueueLock++;
    return (void *)BhQueueLock;
}

void RdcuMsSlUnlock(void *Token)
{
    (void)Token;
    if (BhQueueLock != 0) {
        BhQueueLock--;
        RdcuMsBhLeave();
    }
}

void RdcuMsSlWake(void)
{
    RDCU_U32 i;

    for (i = 0; i < RdcuMsBhN; i++) {
        if (RdcuMsBhHcs[i].state == RDCUMS_BH_STARTED) {
            RdcuSvcWakeWork(&RdcuMsBhHcs[i]);
        }
    }
}


UCHAR RdcuMsSlDevice(RDCUCL_HOST *Host)
{
    RDCU_U32 i;

    RDCU_DEV *dev = RdcuClChDev(Host);
    for (i = 0; i < RDCUMS_BH_DEVS; i++) {
        if (RdcuMsBhDevs[i].dev == dev) return (UCHAR)i;
    }
    return 0xFF;
}

void OsScsiMediaChange(int Slot)
{
    BhLogDec("rdcumsbv: the medium of slot changed", (RDCU_U32)Slot);
}

/* ------------------------------------------------------------------ */
/* A device presented: its line, then the class binding                */
/* ------------------------------------------------------------------ */

/* The class binding and the slot layer keep one presentation's state
   (rdcuclcb.c's device being presented, rdcumssl.c's arrivals): with work
   entries parking, a second controller's presentation could begin while
   the first is parked inside it. So one presentation at a time: a work
   entry that finds another controller's presentation running waits,
   parking, until it ends. */

static RDCU_STATUS BhPresent(RDCU_HOST *Host, RDCU_DEV *Dev)
{
    RDCU_DEV_INFO di;
    RDCU_STATUS s;

    s = RdcuDevInfo(Dev, &di);
    if (s == RDCU_OK) {
        const UCHAR *d = di.Config, *end = d != RDCU_NULL ? d + di.ConfigLength : RDCU_NULL;
        BhLogHex("rdcumsbv: device vid:pid", ((RDCU_U32)di.Device[8] << 16) |
                 ((RDCU_U32)di.Device[9] << 24) | di.Device[10] | ((RDCU_U32)di.Device[11] << 8), 8);
        BhLogDec("  port", di.Port);
        BhLogDec("  speed", di.Speed);
        BhLogDec("  route", di.Route);
        RdcuMsBhLog("  address unavailable in the pinned host contract");
        while (d != RDCU_NULL && end - d >= 2 && d[0] >= 2 && d[0] <= end - d) {
            if (d[1] == 4 && d[0] >= 9) {
                BhLogDec("  interface", d[2]);
                BhLogDec("  alternate", d[3]);
                BhLogHex("  class/subclass/protocol", ((RDCU_U32)d[5] << 16) | ((RDCU_U32)d[6] << 8) | d[7], 6);
            }
            d += d[0];
        }
    }
    while (RdcuMsBhPresenter != RDCU_NULL && RdcuMsBhPresenter != Host) {
        if (RdcuSvcSleep(Host, 1) == RDCU_WAIT_CANCELLED) {
            break;
        }
    }
    if (RdcuMsBhExpired() || (RdcuMsBhPresenter != RDCU_NULL && RdcuMsBhPresenter != Host)) {
        RdcuMsBhLog("rdcumsbv: device presented at the enumeration deadline; no class bound");
        return RDCU_OK;
    }
    RdcuMsBhPresenter = Host;
    s = RdcuClCbPresent(Host, Dev);
    RdcuMsBhPresenter = RDCU_NULL;
    return s;
}

/* Only after positive ownership: size BAR0 with decoding disabled, restore
   it before mapping, then give the core the register window. PCI 3.0 6.2.5.1.
   A high 64-bit BAR is refused by this below-4-GB host. */
static int BhWindow(struct RdcuHost *H, RDCU_START *Start)
{
    unsigned long bar, mask, cmd, off = H->type == RDCUMS_BH_UHCI ? 0x20 : 0x10;
    RDCU_U32 moved;
    unsigned short c;
    bar = BhCfg(H->bdf, off);
    cmd = BhCfg(H->bdf, 4) & 0xFFFF;
    if (bar == 0 || bar == 0xFFFFFFFFUL || cmd == 0xFFFF) return 0;
    if (!(bar & 1) && (bar & 6) == 4 && BhCfg(H->bdf, off + 4) != 0) return 0;
    H->pci_cmd = cmd;
    c = (unsigned short)(cmd & ~3UL);
    if (RdcuSvcPciWrite(H, 4, &c, 2, &moved) != RDCU_OK) return 0;
    /* the sizing and the restore as one section: nothing else may move CF8h
       between a write's address and its data, nor see the BAR all ones */
    RdcuMsBhEnter();
    (void)_outpd(0xCF8, RdcuMsBqPciAddr(H->bdf >> 8, (H->bdf >> 3) & 31, H->bdf & 7, off));
    (void)_outpd(0xCFC, 0xFFFFFFFFUL);
    mask = BhCfg(H->bdf, off);
    (void)_outpd(0xCF8, RdcuMsBqPciAddr(H->bdf >> 8, (H->bdf >> 3) & 31, H->bdf & 7, off));
    (void)_outpd(0xCFC, bar);
    RdcuMsBhLeave();
    c = (unsigned short)cmd;
    (void)RdcuSvcPciWrite(H, 4, &c, 2, &moved);
    if (H->type == RDCUMS_BH_UHCI) {
        if (!(bar & 1)) return 0;
        Start->Windows[0].Kind = RDCU_WINDOW_IO;
        Start->Windows[0].Port = bar & 0xFFFC;
        Start->Windows[0].Length = 32;
    } else {
        if ((bar & 1) || (bar & 6) == 2) return 0;
        H->bar_len = ~(mask & ~15UL) + 1;
        if (H->bar_len < 256 || H->bar_len > 0x1000000UL) return 0;
        if (RdcuSvcPhysMap(H, bar & ~15UL, H->bar_len, &H->regs) != RDCU_OK) return 0;
        Start->Windows[0].Kind = RDCU_WINDOW_MEMORY;
        Start->Windows[0].Base = H->regs;
        Start->Windows[0].Length = H->bar_len;
    }
    c = (unsigned short)(cmd | (H->type == RDCUMS_BH_UHCI ? 1 : 2));
    (void)RdcuSvcPciWrite(H, 4, &c, 2, &moved);
    Start->PciCommand = cmd;
    Start->PciCommandValid = RDCU_TRUE;
    return 1;
}

static RDCUCL_STATUS BhBotAttach(RDCU_HOST *Host, RDCU_DEV *Dev, const UCHAR *If, const UCHAR *End)
{
    RDCUCL_STATUS status;
    if (If[7] != 0x50) return RDCUCL_E_NOT_SUPPLIED;
    RdcuMsSlAttachBegin();
    status = RdcuClChAttach(&RdcuMsClass, 0, Host, Dev, If, End, NULL);
    RdcuMsSlAttachEnd();
    return status;
}

static const RDCUCL_CB_ROW BhBotRow = {
    "storage", 8, RDCUCL_CB_ANY, BhBotAttach, NULL, MscLeft, MscService, MscTick
};

/* Read-only diagnostic requests; static storage survives a kept transfer. */
static SCSI_REQ BhReadReq;
static UCHAR BhSector[4096];
static int BhReadBusy;

struct BhBpbRead {
    int Slot;
    ULONG BlockSize;
};

static int BhRead(void *Context, unsigned long Lba, unsigned char *Buffer)
{
    const struct BhBpbRead *si = (const struct BhBpbRead *)Context;
    unsigned long i;
    if (BhReadBusy || RdcuMsBhExpired()) return 0;
    RdcuClUtSet(&BhReadReq, 0, sizeof(BhReadReq));
    BhReadReq.Target = (UCHAR)si->Slot;
    BhReadReq.CdbLength = 10;
    BhReadReq.Direction = SCSI_DIR_IN;
    BhReadReq.Cdb[0] = 0x28;       /* SBC READ(10), one logical block */
    for (i = 0; i < 4; i++) BhReadReq.Cdb[2 + i] = (UCHAR)(Lba >> ((3 - i) * 8));
    BhReadReq.Cdb[8] = 1;
    BhReadReq.Data = BhSector;
    BhReadReq.DataLength = si->BlockSize;
    BhReadBusy = 1;
    if (!UsbScsiExecute(&BhReadReq)) return 0;
    /* Any failure keeps this diagnostic buffer: the slot layer maps kept
       transfers to an ordinary SRB error, so never infer that it is free. */
    if (BhReadReq.SrbStatus == SRBST_SUCCESS && BhReadReq.Transferred == si->BlockSize) {
        BhReadBusy = 0;
        RdcuClUtCopy(Buffer, BhSector, si->BlockSize);
        return 1;
    }
    RdcuMsBhLog("rdcumsbv: diagnostic read failed; its buffer kept for the session");
    return 0;
}

static void BhBpb(void *Context, unsigned long Lba, const unsigned char *Sector)
{
    RDCUMS_BP_LINE line;
    unsigned int i;
    (void)Context;
    BhLogDec("rdcumsbv: FAT boot sector lba", Lba);
    RdcuMsBpBegin(&line, "BPB bytes 0b..59");
    for (i = 11; i < 90; i++) {
        RdcuMsBpHex(&line, Sector[i], 2);
        if ((i - 10) % 24 == 0) { RdcuMsBhLog(line.Text); RdcuMsBpBegin(&line, "BPB continued"); }
    }
    RdcuMsBhLog(line.Text);
}

static void BhUnits(void)
{
    unsigned long i;
    static UCHAR buffer[4096];
    static unsigned long logged;
    /* a presentation parked inside the class binding may still be using a
       unit's storage instance (its other LUNs, its partition scan): no
       diagnostic read until it ends */
    if (RdcuMsBhPresenter != RDCU_NULL) {
        return;
    }
    for (i = 0; i < UsbScsiSlotCount && !RdcuMsBhExpired(); i++) {
        SCSI_SLOT_INFO si;
        struct BhBpbRead read;
        UsbScsiGetSlot((int)i, &si);
        if (!si.Present || si.Protocol != 0x50 || !si.MediaReady || (logged & (1UL << i))) continue;
        logged |= 1UL << i;
        BhLogDec("rdcumsbv: unit slot", i);
        BhLogDec("  lun", si.Lun);
        BhLogHex("  last lba high", si.LastLbaHigh, 8);
        BhLogHex("  last lba low", si.LastLbaLow, 8);
        BhLogDec("  block bytes", si.BlockSize);
        if (!si.MediaReady || si.BlockSize < 512 || si.BlockSize > sizeof(buffer)) continue;
        read.Slot = (int)i;
        read.BlockSize = si.BlockSize;
        if (!RdcuMsBqFat(BhRead, BhBpb, &read, buffer, si.BlockSize,
                         si.LastLbaHigh ? 0xFFFFFFFFUL : si.LastLbaLow))
            RdcuMsBhLog("rdcumsbv: FAT diagnostic walk incomplete or no partition table");
    }
}

/* ------------------------------------------------------------------ */
/* The -Own leg                                                        */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* The request path (plan step E): one request at a time through the   */
/* unit core's own entry, its per-stage bound given, kept and gone     */
/* told apart                                                          */
/* ------------------------------------------------------------------ */

#define BH_IO_OK        0
#define BH_IO_ERROR     1
#define BH_IO_KEPT      2       /* a transfer of the instance kept: its buffer never reused */
#define BH_IO_GONE      3       /* the unit or its device gone */

static UCHAR BhIoSense[18];

/* Count 512-byte blocks at Lba (64-bit as two words) to or from Buffer,
   which is the VxD's own memory (the core's DMA reaches only it). Unit is
   the slot's unit, Generation its medium generation when matched: a
   different one answers GONE before anything is sent. *Done the blocks
   moved. Work context of no controller (the hook or Device_Init's loop);
   the core's waits are served inline there. */
static int BhIo(RDCUMS_UNIT *Unit, unsigned long Generation, int Write,
                unsigned long LbaLow, unsigned long LbaHigh, unsigned long Count,
                void *Buffer, unsigned long TimeoutMs, unsigned long *Done)
{
    RDCUMS_UNIT_INFO ui;
    RDCUMS_REQ q;
    unsigned long i;

    *Done = 0;
    if (Unit == RDCU_NULL || Count == 0 || Count > 0xFFFFUL) {
        return BH_IO_ERROR;
    }
    RdcuMsUnitInfo(Unit, &ui);
    if (ui.Gone || !ui.MediumReady || ui.BlockSize != 512UL || ui.Inst == RDCU_NULL ||
        (Generation != 0 && ui.MediumGen != Generation)) {
        return BH_IO_GONE;
    }
    RdcuClUtSet(&q, 0, sizeof(q));
    q.Unit = Unit;
    if (LbaHigh == 0) {
        q.Cdb[0] = (UCHAR)(Write ? 0x2A : 0x28);        /* SBC WRITE(10), READ(10) */
        for (i = 0; i < 4; i++) q.Cdb[2 + i] = (UCHAR)(LbaLow >> ((3 - i) * 8));
        q.Cdb[7] = (UCHAR)(Count >> 8);
        q.Cdb[8] = (UCHAR)Count;
        q.CdbLength = 10;
    } else {
        q.Cdb[0] = (UCHAR)(Write ? 0x8A : 0x88);        /* WRITE(16), READ(16) */
        for (i = 0; i < 4; i++) q.Cdb[2 + i] = (UCHAR)(LbaHigh >> ((3 - i) * 8));
        for (i = 0; i < 4; i++) q.Cdb[6 + i] = (UCHAR)(LbaLow >> ((3 - i) * 8));
        q.Cdb[12] = (UCHAR)(Count >> 8);
        q.Cdb[13] = (UCHAR)Count;
        q.CdbLength = 16;
    }
    q.Direction = (UCHAR)(Write ? RDCUMS_DIR_OUT : RDCUMS_DIR_IN);
    q.Data = Buffer;
    q.DataLength = Count * 512UL;
    q.TimeoutMs = TimeoutMs;
    q.Sense = BhIoSense;
    q.SenseRoom = (UCHAR)sizeof(BhIoSense);
    RdcuMsExecute(ui.Inst, &q);
    if (q.Status == RDCUMS_S_KEPT) {
        return BH_IO_KEPT;
    }
    if (q.Status == RDCUMS_S_NO_DEVICE) {
        return BH_IO_GONE;
    }
    *Done = q.Transferred / 512UL;
    if (q.Status != RDCUMS_S_SUCCESS || q.Transferred != Count * 512UL) {
        return BH_IO_ERROR;
    }
    return BH_IO_OK;
}

/* ------------------------------------------------------------------ */
/* The matching phase (plan step D) and the drives served (step F's     */
/* half on this side)                                                   */
/* ------------------------------------------------------------------ */

#define BH_MATCH_BUDGET_MS  3000UL
#define BH_MATCH_STAGE_MS   1000UL      /* a matching read's per-stage bound */
#define BH_SERVE_STAGE_MS   5000UL      /* a served call's per-stage bound */

struct BhServed {
    unsigned int    Number;             /* the BIOS drive, 80h and up */
    int             Slot;               /* the slot the unit was in at the match */
    unsigned long   Identity;           /* the device's identity and LUN then */
    unsigned long   Gen;                /* the unit's medium generation then */
    RDCUMS_BI_DRIVE Bi;
};
/* The binding is checked again before every call, by slot, identity and
   generation, the unit looked up afresh: no pointer to a unit is kept
   across a pass, in which the unit may leave and be freed. */
static struct BhServed BhServedDrives[RDCUMS_BS_DRIVES];
static unsigned int BhServedN;
static RDCUMS_BS_STATE BhServeState;
static RDCUMS_UNIT *BhServeUnit;        /* the unit Prepare found, for the Io right after it */
static int BhBounceRetired;             /* a kept transfer holds a buffer: nothing more is sent */
static unsigned char BhBounce[127UL * 512UL];
static unsigned long BhServedCalls;

static RDCUMS_BM_DRIVE BhMDrives[RDCUMS_BM_DRIVES];
static RDCUMS_BM_UNIT BhMUnits[RDCUMS_BM_UNITS];
static RDCUMS_UNIT *BhMUnit[RDCUMS_BM_UNITS];
static unsigned long BhMGen[RDCUMS_BM_UNITS];
static RDCUMS_BM_WORK BhMWork;
static RDCUMS_BM_RESULT BhMResult;
static unsigned char BhMSector[512];
static RDCU_U32 BhMEnd;

/* The match's read: one boot sector through the unit core, refused once
   the phase's budget is spent (the edge is then unknown). */
static int BhMatchRead(void *Context, unsigned int Unit, unsigned long Lba, unsigned char *Sector)
{
    unsigned long done;
    int r;

    (void)Context;
    if (BhBounceRetired || Unit >= RDCUMS_BM_UNITS || (RDCU_I32)(RdcuSvcClockMs() - BhMEnd) >= 0) {
        return 0;
    }
    r = BhIo(BhMUnit[Unit], BhMGen[Unit], 0, Lba, 0, 1, BhMSector, BH_MATCH_STAGE_MS, &done);
    if (r == BH_IO_KEPT) {
        BhBounceRetired = 1;            /* the sector buffer held: no request after it */
        RdcuMsBhLog("rdcumsbv: a matching read's transfer kept: nothing will be served");
        return 0;
    }
    if (r != BH_IO_OK) {
        return 0;
    }
    RdcuClUtCopy(Sector, BhMSector, 512);
    return 1;
}

static void BhMatch(void)
{
    static const char *const reasons[5] = { "matched", "no fit", "ambiguous", "unresolved", "unknown edge" };
    unsigned int nd, nu = 0, d, u;
    int slot;

    nd = RdcuMsBvDriveCount();
    if (nd > RDCUMS_BM_DRIVES) {
        RdcuMsBhLog("rdcumsbv: match: more BIOS drives than the match takes: none served");
        return;
    }
    for (d = 0; d < nd; d++) {
        RdcuMsBpCopyBm(RdcuMsBvDrive(d), &BhMDrives[d]);
    }
    for (slot = 0; slot < (int)UsbScsiSlotCount && nu < RDCUMS_BM_UNITS; slot++) {
        RDCUMS_UNIT *unit = UsbScsiSlotUnit(slot);
        RDCUMS_UNIT_INFO ui;
        if (unit == RDCU_NULL) continue;
        RdcuMsUnitInfo(unit, &ui);
        if (ui.Protocol != 0x50 || !ui.MediumReady || ui.Type != 0) continue;
        BhMUnit[nu] = unit;
        BhMGen[nu] = ui.MediumGen;
        BhMUnits[nu].Id = (unsigned long)slot;
        /* a unit whose presentation still runs, or that is going, is not
           weighed: its edges are unknown */
        BhMUnits[nu].Eligible = (RdcuMsBhPresenter == RDCU_NULL && !ui.Gone) ? 1U : 0U;
        BhMUnits[nu].BlockSize = ui.BlockSize;
        BhMUnits[nu].LastLow = ui.LastLbaLow;
        BhMUnits[nu].LastHigh = ui.LastLbaHigh;
        nu++;
    }
    BhLogDec("rdcumsbv: match bios drives", nd);
    BhLogDec("  units", nu);
    BhMEnd = RdcuSvcClockMs() + BH_MATCH_BUDGET_MS;
    RdcuMsBmMatch(BhMDrives, nd, BhMUnits, nu, BhMatchRead, RDCU_NULL, &BhMWork, &BhMResult);
    for (d = 0; d < nd; d++) {
        unsigned int why = BhMResult.Reason[d];
        RdcuMsBhLog("rdcumsbv: match drive");
        BhLogHex("  number", RdcuMsBvDrive(d)->Number, 2);
        RdcuMsBhLog(why < 5 ? reasons[why] : "?");
        for (u = 0; u < nu; u++) {
            BhLogDec("  edge unit slot", BhMUnits[u].Id);
            BhLogDec("    state", BhMResult.Edge[d][u].State);
            BhLogDec("    field", BhMResult.Edge[d][u].Field);
        }
        if (why == RDCUMS_BM_MATCHED && !BhBounceRetired && BhServedN < RDCUMS_BS_DRIVES) {
            struct BhServed *s = &BhServedDrives[BhServedN];
            RDCUMS_UNIT_INFO ui;
            for (u = 0; u < nu && BhMUnits[u].Id != BhMResult.Id[d]; u++) {
            }
            if (u == nu) continue;
            RdcuMsUnitInfo(BhMUnit[u], &ui);
            s->Number = RdcuMsBvDrive(d)->Number;
            s->Slot = (int)BhMUnits[u].Id;
            s->Identity = ui.Identity;
            s->Gen = BhMGen[u];
            RdcuMsBpCopyBi(RdcuMsBvDrive(d), &s->Bi);
            BhServedN++;
            BhLogHex("rdcumsbv: serving drive", s->Number, 2);
            BhLogDec("  from unit slot", BhMUnits[u].Id);
        }
    }
}

/* The served drives, for the hook (rdcumsbv.c). */
int RdcuMsOwnDrive(unsigned int Number)
{
    unsigned int i;

    for (i = 0; i < BhServedN; i++) {
        if (BhServedDrives[i].Number == (Number & 0xFFU)) {
            return (int)i;
        }
    }
    return -1;
}

/* rdcumsbs.c's Prepare: one pass of the work entries (a parked one
   resumes, the class's service runs), then the binding looked up afresh. */
static unsigned int BhPrepare(void *Context, unsigned int Drive)
{
    struct BhServed *s = &BhServedDrives[Drive];
    RDCUMS_UNIT_INFO ui;
    RDCUMS_UNIT *unit;

    (void)Context;
    BhServeUnit = RDCU_NULL;
    (void)RdcuMsBhPass();
    if (RdcuMsBhPresenter != RDCU_NULL) {
        return RDCUMS_BS_BUSY;
    }
    if (BhBounceRetired) {
        return RDCUMS_BS_GONE;
    }
    unit = UsbScsiSlotUnit(s->Slot);
    if (unit == RDCU_NULL) {
        return RDCUMS_BS_GONE;
    }
    RdcuMsUnitInfo(unit, &ui);
    if (ui.Gone || ui.Identity != s->Identity || ui.MediumGen != s->Gen) {
        return RDCUMS_BS_GONE;
    }
    BhServeUnit = unit;
    return RDCUMS_BS_READY;
}

/* rdcumsbs.c's Io, right after a READY Prepare (no pass between). */
static unsigned int BhServeIo(void *Context, unsigned int Drive, unsigned int Kind,
                              unsigned long LbaLow, unsigned long LbaHigh,
                              unsigned int Count, unsigned int *Done)
{
    unsigned long done = 0;
    int r;

    (void)Context;
    *Done = 0;
    if (BhServeUnit == RDCU_NULL) {
        return RDCUMS_BS_IO_GONE;
    }
    BhServedCalls++;
    r = BhIo(BhServeUnit, BhServedDrives[Drive].Gen, Kind == RDCUMS_BI_WRITE, LbaLow, LbaHigh,
             Count, BhBounce, BH_SERVE_STAGE_MS, &done);
    *Done = (unsigned int)done;
    if (r == BH_IO_KEPT) {
        BhBounceRetired = 1;
        RdcuMsBhLog("rdcumsbv: a served transfer kept: the drives answer 80h from now");
        return RDCUMS_BS_IO_GONE;
    }
    if (r == BH_IO_GONE) {
        RdcuMsBhLog("rdcumsbv: a served drive's unit gone or replaced: 80h from now");
        return RDCUMS_BS_IO_GONE;
    }
    return r == BH_IO_OK ? RDCUMS_BS_IO_OK : RDCUMS_BS_IO_ERROR;
}

/* One served call (the hook, rdcumsbv.c): Mem the calling VM's V86 space,
   Nested 1 when another served call runs. Returns the byte for 40:74h. */
unsigned int RdcuMsOwnServeCall(int I, int Nested, RDCUMS_BI_REGS *R, const RDCUMS_BI_MEM *Mem)
{
    RDCUMS_BS_OPS o;

    o.Context = RDCU_NULL;
    o.Prepare = BhPrepare;
    o.Io = BhServeIo;
    o.Bounce = BhBounce;
    o.BounceBytes = sizeof(BhBounce);
    o.Mem = *Mem;
    return RdcuMsBsServe(&BhServeState, &o, (unsigned int)I, &BhServedDrives[I].Bi, Nested, R);
}

void RdcuMsOwn(void)
{
    RDCU_SETTING set[RDCU_SET_COUNT];
    RDCU_U32 i, order, resolution;
    static const RDCU_U32 startOrder[4] = { RDCUMS_BH_EHCI, RDCUMS_BH_UHCI, RDCUMS_BH_OHCI, RDCUMS_BH_XHCI };

    /* the storage class's row and the slot layer (rdcumssg.c, rdcumssl.c) */
    RdcuMsBhBind.present = BhPresent;
    RdcuMsBhBind.absent = RdcuClCbAbsent;
    RdcuMsBhBind.absent_done = RdcuClCbAbsentDone;
    RdcuMsBhBind.reset_begin = RdcuClAcResetBegin;
    RdcuMsBhBind.reset_restore = RdcuClAcResetRestore;
    RdcuMsBhBind.reset_end = RdcuClAcResetEnd;
    RdcuMsBhBind.xfer_kept = RdcuClAcXferKept;
    RdcuMsBhBind.service = RdcuClCbService;
    RdcuMsBhBind.tick = RdcuClCbTick;
    if (RdcuClCbRegister(&BhBotRow) != RDCUCL_OK) {
        RdcuMsBhLog("rdcumsbv: the storage class was not registered");
    }
    /* the clock's resolution, the system time's step over 100 ms (record
       0049, question 1146); no step, or one above 16 ms, takes nothing */
    resolution = RdcuMsBhClockStep(100UL);
    BhLogDec("rdcumsbv: system time step ms", resolution);
    if (resolution == 0) {
        RdcuMsBhLog("rdcumsbv: the system time gives no usable step: no controller taken");
        return;
    }
    UsbScsiInit();
    RdcuMsBhSettings(set);
    RdcuMsOwnScan();
    BhGroups();

    RdcuMsBhDeadline = RdcuSvcClockMs() + 10000UL;
    /* start each controller the ownership named ours, polled, and let the
       work loop enumerate it (the bound is the caller's, section 13.3). */
    for (order = 0; order < 4; order++) for (i = 0; i < RdcuMsBhN; i++) {
        struct RdcuHost *h = &RdcuMsBhHcs[i];
        RDCU_START start;
        RDCU_U32 k;

        if (h->type != startOrder[order]) continue;
        if (RdcuMsBhExpired()) break;
        if (h->state != RDCUMS_BH_FOUND) {
            continue;
        }
        /* the work entry's own stack first, so that every controller
           admitted parks its waits (record 0007): without one it is not
           started at all, never run with waits it could not park */
        if (h->work_stack == RDCU_NULL) {
            h->work_stack = (RDCU_U32 *)RdcuSvcMemAlloc(RDCUMS_BH_WORK_STACK);
        }
        if (h->work_stack == RDCU_NULL) {
            RdcuMsBhLog("rdcumsbv: no work stack for a controller: not started");
            h->state = RDCUMS_BH_FAILED;
            continue;
        }
        h->status = RdcuCtlCreate(h, &h->id, &h->ctl);
        if (h->status != RDCU_OK) {
            BhLogHex("rdcumsbv: a controller's create failed, status", (RDCU_U32)h->status, 8);
            h->state = RDCUMS_BH_FAILED;
            continue;
        }
        h->state = RDCUMS_BH_CREATED;
        (void)RdcuClAcSetCtl(h, h->ctl);
        start.Version = RDCU_CONTRACT_VERSION;
        start.Size = sizeof(start);
        start.Id = h->id;
        start.Settings = set;
        /* The shared fill supplies every indexed row, including absent ETE. */
        start.SettingCount = RDCU_SET_COUNT;
        start.SettingsVersion = RDCU_SET_TABLE_VERSION;
        start.IrqMode = RDCU_IRQ_NONE;
        start.ClockResolutionMs = resolution;
        start.TickMs = 1;
        start.FineRate = 0;
        /* _PageAllocate zeroes each fresh DMA run. Device_Init runs inline
           without qualified segments, so contract start polls keep their
           initial stall budget before sleeping. */
#if RDCU_CONTRACT_MINOR >= 43UL
        start.Caps = RDCU_CAP_DMA_ZEROED;
#else
        start.Caps = 0;
#endif
        start.PciCommand = 0;
        start.PciCommandValid = RDCU_FALSE;
#if RDCU_CONTRACT_MINOR >= 25UL
        start.Firmware = RDCU_NULL;  /* no earlier owner's record: the firmware's state is read (core record 0073) */
#endif
        for (k = 0; k < RDCU_WINDOWS_MAX; k++) {
            start.Windows[k].Base = RDCU_NULL;
            start.Windows[k].Length = 0;
            start.Windows[k].Kind = RDCU_WINDOW_NONE;
            start.Windows[k].Port = 0;
        }
        if (!BhWindow(h, &start)) {
            RdcuMsBhLog("rdcumsbv: register window refused");
            (void)RdcuClAcSetCtl(h, RDCU_NULL);
            RdcuCtlDestroy(h->ctl); h->ctl = RDCU_NULL;
            h->state = RDCUMS_BH_FAILED;
            continue;
        }
        h->status = RdcuCtlStart(h->ctl, &start, &h->started);
        if (h->status != RDCU_OK) {
            BhLogHex("rdcumsbv: a controller's start failed, status", (RDCU_U32)h->status, 8);
            BhLogHex("  fail reason", h->fail_reason, 8);
            RdcuCtlClose(h->ctl);
            RdcuCtlRelease(h->ctl);
            (void)RdcuClAcSetCtl(h, RDCU_NULL);
            RdcuCtlDestroy(h->ctl); h->ctl = RDCU_NULL;
            h->state = RDCUMS_BH_FAILED;
            continue;
        }
        h->state = RDCUMS_BH_STARTED;
        h->work_last = RDCU_WORK_IDLE;
        h->wake = 1;
        BhLogDec("rdcumsbv: a controller started, instance", i);
    }
    /* a controller refused after its stack was allocated never ran on it */
    for (i = 0; i < RdcuMsBhN; i++) {
        struct RdcuHost *h = &RdcuMsBhHcs[i];
        if (h->state == RDCUMS_BH_FAILED && h->work_stack != RDCU_NULL) {
            RdcuSvcMemFree(h->work_stack);
            h->work_stack = RDCU_NULL;
        }
    }
    for (i = 0; i < RdcuMsBhN && RdcuMsBhHcs[i].state != RDCUMS_BH_STARTED; i++) {
    }
    if (i == RdcuMsBhN) {
        RdcuMsBhLog("rdcumsbv: no controller started: no enumeration window");
        return;
    }
    while (!RdcuMsBhExpired()) {
        (void)RdcuMsBhPass();
        BhUnits();
        RdcuMsBhStallUs(1000);
    }
    RdcuMsBhLog("rdcumsbv: enumeration window ended (10 seconds)");
    /* admission is closed now (no new presentation, BhPresent): the work
       already admitted finishes under its own bounds; passes go on while a
       work entry is parked or a presentation runs, for at most 3 s (the
       matching phase's budget); one still parked then is resumed by later
       passes (plan step C) */
    {
        RDCU_U32 end = RdcuSvcClockMs() + 3000UL;
        while (RdcuMsBqDrainMore(RdcuMsBhParked(), RdcuMsBhPresenter != RDCU_NULL,
                                 RdcuSvcClockMs(), end)) {
            (void)RdcuMsBhPass();
            RdcuMsBhStallUs(1000);
        }
        if (RdcuMsBhParked() != 0) {
            RdcuMsBhLog("rdcumsbv: a work entry still parked after the window: left parked");
        }
    }
    BhMatch();

}
