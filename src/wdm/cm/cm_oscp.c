/*
 * cm_oscp.c - the ASM4242 handover's known-board route on NT, its pure
 * half: the WMI node's raw tables, the members, the read route, ECAM and
 * the boot guard. See cm_oscp.h. The SMBIOS identity, the profiles and
 * their match are rdc-usb-core's src/usb4/cm_oscs.c (cm_oscs.h), which
 * every build of this file links beside it (rdc-usb-core's design record
 * 0064, section 7).
 *
 * DDK-free. C89, no allocation, no lock. IRQL: any.
 */

#include "cm_oscp.h"

#define CM_OSCP_WNODE_ALL   64UL    /* WNODE_ALL_DATA through one pair */
#define CM_OSCP_F_FIXED     0x10UL  /* WNODE_FLAG_FIXED_INSTANCE_SIZE  */

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called within this file. */
static ULONG cmOscpGet32(const UCHAR *p)
{
    return (ULONG)p[0] | ((ULONG)p[1] << 8) | ((ULONG)p[2] << 16) |
           ((ULONG)p[3] << 24);
}

/* `n` bytes at `off` inside `len`, without wrapping. cm_oscs.c keeps a
 * static of its own, the same. */
/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called within this file. */
static BOOLEAN cmOscpIn(ULONG off, ULONG n, ULONG len)
{
    return (BOOLEAN)(off <= len && n <= len - off);
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnSmbios (rdcu_cm_oscnt.c) and the host test
 * (tests/host/test_cm_oscp.c). */
ULONG CmOscpWmiRaw(const UCHAR *buf, ULONG len, const UCHAR **tables,
                   PULONG tlen)
{
    ULONG node;
    ULONG size;
    ULONG next;
    ULONG count;
    ULONG flags;
    ULONG instances;
    ULONG dataOff;
    ULONG dataLen;
    ULONG found;
    ULONG raw;

    node = 0;
    instances = 0;
    found = 0;
    dataOff = 0;
    dataLen = 0;
    for (;;) {
        if (!cmOscpIn(node, CM_OSCP_WNODE_ALL, len)) {
            return CM_OSCP_WNODE_SHORT;
        }
        size = cmOscpGet32(buf + node);
        next = cmOscpGet32(buf + node + 12);
        flags = cmOscpGet32(buf + node + 44);
        count = cmOscpGet32(buf + node + 52);
        if (size < CM_OSCP_WNODE_ALL || !cmOscpIn(node, size, len)) {
            return CM_OSCP_WNODE_SHORT;
        }
        if (count > 1UL || instances + count > 1UL) {
            return CM_OSCP_WNODE_COUNT;
        }
        if (count == 1UL) {
            found = node;
            if ((flags & CM_OSCP_F_FIXED) != 0) {
                dataOff = cmOscpGet32(buf + node + 48);
                dataLen = cmOscpGet32(buf + node + 60);
            } else {
                /* OffsetInstanceDataAndLength[0]: the offset at 60, the
                 * length at 64; the node must hold both. */
                if (size < 68UL) {
                    return CM_OSCP_WNODE_SHORT;
                }
                dataOff = cmOscpGet32(buf + node + 60);
                dataLen = cmOscpGet32(buf + node + 64);
            }
            if (!cmOscpIn(dataOff, dataLen, size)) {
                return CM_OSCP_WNODE_DATA;
            }
        }
        instances += count;
        if (next == 0) {
            break;
        }
        if (next < CM_OSCP_WNODE_ALL || node > 0xFFFFFFFFUL - next ||
            !cmOscpIn(node + next, CM_OSCP_WNODE_ALL, len)) {
            return CM_OSCP_WNODE_LINK;
        }
        node += next;
    }
    if (instances != 1UL) {
        return CM_OSCP_WNODE_COUNT;
    }
    if (dataLen < 8UL) {
        return CM_OSCP_RAW_LENGTH;
    }
    raw = cmOscpGet32(buf + found + dataOff + 4);
    if (raw > dataLen - 8UL) {
        return CM_OSCP_RAW_LENGTH;
    }
    *tables = buf + found + dataOff + 8;
    *tlen = raw;
    return CM_OSCP_OK;
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called at PASSIVE_LEVEL by cmAddDevice (rdcu_cm_entry.c), with no lock held,
 * and the host test. */
ULONG CmOscpMemberRole(ULONG vendor, ULONG device, BOOLEAN bridge,
                       BOOLEAN pciAbove, BOOLEAN anyAbove)
{
    ULONG id;

    id = (vendor & 0xFFFFUL) | ((device & 0xFFFFUL) << 16);
    if (id == CM_OSCP_ID_USP && bridge && pciAbove) {
        return CM_OSCP_R_USP;
    }
    if (id == CM_OSCP_ID_DSP && bridge) {
        return CM_OSCP_R_DSP;
    }
    if (id == CM_OSCP_ID_XHCI && !bridge && anyAbove) {
        return CM_OSCP_R_XHCI;
    }
    return CM_OSCP_R_NONE;
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnSend (rdcu_cm_oscnt.c) and the host test. */
BOOLEAN CmOscpCovered(const ULONG *wantBdf, const ULONG *wantRole, ULONG n,
                      const CM_OSCP_MEMBER *have, ULONG haveCount,
                      PULONG missing)
{
    ULONG i;
    ULONG k;
    BOOLEAN ok;

    for (i = 0; i < n; i++) {
        ok = FALSE;
        for (k = 0; k < haveCount && !ok; k++) {
            ok = (BOOLEAN)(have[k].Role == wantRole[i] &&
                           have[k].Located && have[k].Bdf == wantBdf[i] &&
                           have[k].Started && !have[k].Closed &&
                           !have[k].Gone);
        }
        if (!ok) {
            *missing = i;
            return FALSE;
        }
    }
    return TRUE;
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by CmOscntSystem (rdcu_cm_oscnt.c) with cmOsnLock held, so at
 * DISPATCH_LEVEL there; the function itself needs neither. */
ULONG CmOscpOwed(ULONG owed, ULONG state)
{
    if (state == 5UL) {
        return 1;
    }
    if (state >= 2UL && state <= 4UL) {
        return 0;
    }
    return owed;
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnGuard (rdcu_cm_oscnt.c) and the host test. */
ULONG CmOscgAtBoot(ULONG marker)
{
    if (marker == CM_OSCG_M_ABSENT) {
        return CM_OSCG_GO;
    }
    if (marker == CM_OSCG_M_PRESENT) {
        return CM_OSCG_SKIP_CLEAR;
    }
    return CM_OSCG_SKIP;
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnClear (rdcu_cm_oscnt.c) and the host test. */
BOOLEAN CmOscgClears(ULONG event)
{
    return (BOOLEAN)(event == CM_OSCG_E_ROUTER ||
                     event == CM_OSCG_E_SHUTDOWN);
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnSend (rdcu_cm_oscnt.c) and the host test. */
BOOLEAN CmOscgMaySend(BOOLEAN latched, BOOLEAN written, BOOLEAN flushed)
{
    return (BOOLEAN)(!latched && written && flushed);
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnClear (rdcu_cm_oscnt.c) and the host test. */
ULONG CmOscgCleared(BOOLEAN deleted, BOOLEAN flushed)
{
    if (!deleted) {
        return CM_OSCG_C_KEPT;
    }
    return flushed ? CM_OSCG_C_DONE : CM_OSCG_C_LATCH;
}

/* ---- the read path -------------------------------------------------- */

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnEcamFind (rdcu_cm_oscnt.c), cmOscPhys (rdcu_cm_oscos.c) and
 * the host test. */
BOOLEAN CmOscpRangeHit(const CM_OSCP_RANGE *r, ULONG n, ULONG phys,
                       ULONG bytes)
{
    ULONG lo;
    ULONG hi;
    ULONG endLo;
    ULONG endHi;
    ULONG i;

    if (bytes == 0 || phys > 0xFFFFFFFFUL - (bytes - 1UL)) {
        return TRUE;
    }
    /* The pages spanned: [lo, hi], hi the last byte of the last page. */
    lo = phys & ~0xFFFUL;
    hi = (phys + (bytes - 1UL)) | 0xFFFUL;
    for (i = 0; i < n; i++) {
        if (r[i].BaseHi != 0) {
            continue;
        }
        if (r[i].BytesLo == 0 && r[i].BytesHi == 0) {
            continue;
        }
        /* The range's last byte, held to 4 GB: base + bytes - 1. */
        endHi = r[i].BytesHi;
        endLo = r[i].BaseLo + r[i].BytesLo;
        if (endLo < r[i].BaseLo) {
            endHi++;
        }
        if (endLo == 0) {
            endHi--;
        }
        endLo--;
        if (endHi != 0) {
            endLo = 0xFFFFFFFFUL;
        }
        if (r[i].BaseLo <= hi && endLo >= lo) {
            return TRUE;
        }
    }
    return FALSE;
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnRead (rdcu_cm_oscnt.c) and the host test. */
ULONG CmOscpReadRoute(ULONG have, PULONG need)
{
    *need = 0;
    if ((have & CM_OSCP_HAVE_EX2) != 0) {
        *need = CM_OSCP_HAVE_EX2 | CM_OSCP_HAVE_FWENV;
        return CM_OSCP_RT_B;
    }
    if ((have & CM_OSCP_SYS_130) != 0) {
        *need = CM_OSCP_HAVE_RANGES | CM_OSCP_HAVE_QUERY;
        return CM_OSCP_RT_C;
    }
    if ((have & CM_OSCP_SYS_X86) != 0) {
        *need = CM_OSCP_HAVE_RANGES;
        return CM_OSCP_RT_D;
    }
    return CM_OSCP_RT_NONE;
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnRead (rdcu_cm_oscnt.c) and the host test. */
ULONG CmOscpAfterB(ULONG boot, ULONG scan)
{
    if (boot == CM_OSCP_S_ABSENT) {
        return CM_OSCP_RT_C;
    }
    if (boot != CM_OSCP_S_OBTAINED) {
        return CM_OSCP_RT_NONE;
    }
    if (scan == CM_OSCP_S_OBTAINED) {
        return CM_OSCP_RT_B;
    }
    if (scan == CM_OSCP_S_ABSENT) {
        return CM_OSCP_RT_C;
    }
    return CM_OSCP_RT_NONE;
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnFwTable (rdcu_cm_oscnt.c) and the host test. */
ULONG CmOscpFwTable(BOOLEAN ok, BOOLEAN notFound, ULONG returned, ULONG cap,
                    const UCHAR *table)
{
    ULONG length;
    ULONG sum;
    ULONG i;

    if (!ok) {
        return notFound ? CM_OSCP_S_ABSENT : CM_OSCP_S_REFUSED;
    }
    if (returned < 36UL || returned > cap || table == NULL) {
        return CM_OSCP_S_REFUSED;
    }
    length = (ULONG)table[4] | ((ULONG)table[5] << 8) |
             ((ULONG)table[6] << 16) | ((ULONG)table[7] << 24);
    if (length != returned) {
        return CM_OSCP_S_REFUSED;
    }
    sum = 0;
    for (i = 0; i < length; i++) {
        sum += table[i];
    }
    return ((sum & 0xFFUL) == 0) ? CM_OSCP_S_OBTAINED : CM_OSCP_S_REFUSED;
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnGates (rdcu_cm_oscnt.c) and the host test. */
BOOLEAN CmOscpSystem(BOOLEAN haveVer, ULONG build, BOOLEAN nt5)
{
    if (haveVer) {
        return (BOOLEAN)(build < 22000UL);
    }
    return (BOOLEAN)!nt5;
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Calls CmOscpBoardNextEx; no caller in the driver, only the host test. */
ULONG CmOscpBoardNext(ULONG kept, BOOLEAN reads, BOOLEAN latched,
                      BOOLEAN probed, ULONG flush)
{
    return CmOscpBoardNextEx(kept, reads, latched, FALSE, FALSE, probed,
                             flush);
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnRun (rdcu_cm_oscnt.c) and the host test. */
ULONG CmOscpBoardNextEx(ULONG kept, BOOLEAN reads, BOOLEAN latched,
                        BOOLEAN ecam, BOOLEAN ecamKept, BOOLEAN probed,
                        ULONG flush)
{
    if (kept != CM_OSCP_K_UNKNOWN && kept != CM_OSCP_K_SEND) {
        return CM_OSCP_B_MATCH;
    }
    if (kept == CM_OSCP_K_UNKNOWN && !reads) {
        return CM_OSCP_B_UNKNOWN;
    }
    if (ecam && !reads) {
        return CM_OSCP_B_NOECAM;
    }
    if (latched) {
        return CM_OSCP_B_LATCHED;
    }
    if (ecam && flush == CM_OSCP_F_UNTESTED) {
        /* The key's test before the ECAM base's firmware reads. */
        return CM_OSCP_B_FLUSH;
    }
    if (ecam && flush != CM_OSCP_F_OK) {
        return CM_OSCP_B_DEFER;
    }
    if (ecam && !ecamKept) {
        return CM_OSCP_B_ECAM;
    }
    if (!probed) {
        return CM_OSCP_B_PROBE;
    }
    if (flush == CM_OSCP_F_UNTESTED) {
        return CM_OSCP_B_FLUSH;
    }
    if (flush != CM_OSCP_F_OK) {
        return CM_OSCP_B_DEFER;
    }
    return (kept == CM_OSCP_K_UNKNOWN) ? CM_OSCP_B_READ : CM_OSCP_B_SEND;
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnRun (rdcu_cm_oscnt.c) and the host test. */
BOOLEAN CmOscpKept(const CM_OSCP_KEPT *k, const CM_OSCP_KEPT *now)
{
    if (k->State == CM_OSCP_K_NONE) {
        return TRUE;
    }
    return (BOOLEAN)(k->NhiBdf == now->NhiBdf && k->DspBdf == now->DspBdf &&
                     k->UspBdf == now->UspBdf &&
                     k->RootBdf == now->RootBdf &&
                     k->Pci.RootId == now->Pci.RootId &&
                     k->Pci.UspId == now->Pci.UspId &&
                     k->Pci.DspId == now->Pci.DspId &&
                     k->Pci.NhiId == now->Pci.NhiId &&
                     k->Pci.NhiSubsystem == now->Pci.NhiSubsystem);
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Calls CmOscpProbeEx; no caller in the driver, only the host test. */
ULONG CmOscpProbe(BOOLEAN held, BOOLEAN usable, BOOLEAN aborted,
                  BOOLEAN route, BOOLEAN d0, BOOLEAN aliased, BOOLEAN mbRead,
                  ULONG mb, PULONG why)
{
    return CmOscpProbeEx(held, usable, aborted, route, d0, 0, aliased,
                         mbRead, mb, why);
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnProbe (rdcu_cm_oscnt.c) and the host test. */
ULONG CmOscpProbeEx(BOOLEAN held, BOOLEAN usable, BOOLEAN aborted,
                    BOOLEAN route, BOOLEAN d0, ULONG ecamWhy,
                    BOOLEAN aliased, BOOLEAN mbRead, ULONG mb, PULONG why)
{
    if (!held) {
        *why = 0x10EUL;
        return CM_OSCP_P_DEFER;
    }
    if (!usable) {
        *why = 0x10AUL;
        return CM_OSCP_P_DEFER;
    }
    if (aborted) {
        *why = 0x10BUL;
        return CM_OSCP_P_DEFER;
    }
    if (!route) {
        *why = 0x10BUL;
    } else if (!d0) {
        *why = 0x104UL;
    } else if (ecamWhy != 0) {
        *why = ecamWhy;
    } else if (!mbRead || mb == 0xFFFFFFFFUL) {
        *why = 0x109UL;
    } else if (aliased) {
        *why = 0x112UL;
    } else {
        *why = 0;
    }
    return *why;
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by rdcu_cm_oscnt.c and the host test. */
BOOLEAN CmOscpAliased(ULONG d000, ULONG d100, ULONG d020, ULONG d420)
{
    return (BOOLEAN)(d100 == d000 || d420 == d020);
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnGates (rdcu_cm_oscnt.c) and the host test. */
BOOLEAN CmOscpExtAllowed(BOOLEAN haveVer)
{
    return haveVer;
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnGates (rdcu_cm_oscnt.c) and the host test. */
BOOLEAN CmOscpEcamSystem(BOOLEAN haveVer, ULONG major, ULONG minor,
                         BOOLEAN amd64)
{
    if (!haveVer) {
        return TRUE;
    }
    if (major != 5UL) {
        return FALSE;
    }
    return (BOOLEAN)((minor == 1UL && !amd64) || (minor == 2UL && amd64));
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnEcRd and cmOsnMbWr (rdcu_cm_oscnt.c) and the host test. */
BOOLEAN CmOscpEcamOffset(ULONG offset, BOOLEAN write)
{
    if (offset == 0x420UL || offset == 0x430UL) {
        return TRUE;
    }
    if (write) {
        return FALSE;
    }
    return (BOOLEAN)(offset == 0UL || offset == 0x08UL || offset == 0x18UL ||
                     offset == 0x20UL || offset == 0x100UL);
}

/* IRQL: any; pure, no lock (the file's header): touches only its arguments.
 * Called by cmOsnEcamCheck (rdcu_cm_oscnt.c) and the host test. */
ULONG CmOscpEcamCheck(const ULONG *route, const ULONG *ecam, ULONG sec,
                      ULONG d100, ULONG d420)
{
    ULONG i;

    if (ecam[0] != CM_OSCP_ID_USP) {
        return CM_OSCP_E_ID;
    }
    for (i = 0; i < 4UL; i++) {
        if (route[i] != ecam[i]) {
            return CM_OSCP_E_DIFFERS;
        }
    }
    if ((ecam[1] >> 16) != 0x0604UL) {
        return CM_OSCP_E_CLASS;
    }
    if (((ecam[2] >> 8) & 0xFFUL) != sec) {
        return CM_OSCP_E_BUS;
    }
    if (CmOscpAliased(ecam[0], d100, ecam[3], d420)) {
        return CM_OSCP_E_ALIAS;
    }
    return CM_OSCP_E_OK;
}
