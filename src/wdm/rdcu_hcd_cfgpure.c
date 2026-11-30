/*
 * rdcu_hcd_cfgpure.c - the walk and judgement of a select's interface
 * entries and the writing of their answers, the pure half of
 * rdcu_hcd_cfg.c's SELECT_CONFIGURATION and SELECT_INTERFACE on the device
 * layer's entries (design record 0060, section 17.2; rdcu_hcd_cfgpure.h).
 *
 * Each judgement is the one rdc-usb-core's hcdCfgSelectOnce and
 * hcdCfgSelectInterface make of the entries today (xhci_cfgctl.c), made
 * here before anything is changed (question 1622); each answer is written
 * member by member as rdcu_hcd_cfg.c's hcdCfgSelectWrite writes it.
 *
 * Calls no kernel service and takes no lock: every function here runs at
 * any IRQL its caller is at, and reads and writes only what it is given.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcu_hcd_cfgpure.h"

/* ------------------------------------------------------------------ */
/* Verdicts                                                             */
/* ------------------------------------------------------------------ */

/* IRQL: any; takes no lock and calls no kernel service. */
LONG RdcuCfgpUsbd(ULONG verdict)
{
    if (verdict == RDCU_CFGP_OK) {
        return RDCU_CFGP_USBD_SUCCESS;
    }
    if (verdict == RDCU_CFGP_TOO_SMALL) {
        return RDCU_CFGP_USBD_BUFFER_TOO_SMALL;
    }
    return RDCU_CFGP_USBD_INVALID_PARAMETER;
}

/* ------------------------------------------------------------------ */
/* The answers' writers                                                 */
/* ------------------------------------------------------------------ */

/* The interface's outputs, as hcdCfgSelectWrite writes an entry the core
 * answered: class, subclass, protocol, the interface's cookie and its
 * pipes' count. IRQL: any; takes no lock and calls no kernel service. */
VOID RdcuCfgpIfaceAnswer(PRDCU_CFGP_IFACE_INFO ii,
                         const XHCI_PIPE_IFACE *iface)
{
    ii->Class = (UCHAR)iface->InterfaceClass;
    ii->SubClass = (UCHAR)iface->InterfaceSubClass;
    ii->Protocol = (UCHAR)iface->InterfaceProtocol;
    ii->InterfaceHandle = RDCU_CFGP_IFACE_COOKIE(iface->InterfaceNumber);
    ii->NumberOfPipes = iface->EndpointCount;
}

/* Pipe `e`'s answer: the five members hcdCfgSelectWrite writes, and no
 * other (MaximumTransferSize and PipeFlags are the client's, as today).
 * IRQL: any; takes no lock and calls no kernel service. */
VOID RdcuCfgpPipeAnswer(PRDCU_CFGP_IFACE_INFO ii, ULONG e,
                        const RDCU_CFGP_ANSWER *a)
{
    ii->Pipes[e].MaximumPacketSize = (USHORT)a->MaxPacketSize;
    ii->Pipes[e].EndpointAddress = (UCHAR)a->Address;
    ii->Pipes[e].Interval = (UCHAR)a->Interval;
    ii->Pipes[e].PipeType = a->Type;
    ii->Pipes[e].PipeHandle = a->Handle;
}

/* An entry too short for its alternate's pipes answered with the Length
 * it needs, as both shipping usbport binaries answer it (rdcu_hcd_cfg.c,
 * hcdCfgNeedLength), so a caller that resizes from it can retry.
 * IRQL: any; takes no lock and calls no kernel service. */
VOID RdcuCfgpNeedLength(PRDCU_CFGP_IFACE_INFO ii, ULONG endpoints)
{
    ii->Length = (USHORT)(RDCU_CFGP_FIXED + endpoints * RDCU_CFGP_PIPE_BYTES);
}

/* The first `endpoints` pipes' handles written NULL, so that a reused
 * URB's old handles name nothing once the entry is judged sound.
 * IRQL: any; takes no lock and calls no kernel service. */
VOID RdcuCfgpClearHandles(PRDCU_CFGP_IFACE_INFO ii, ULONG endpoints)
{
    ULONG e;

    for (e = 0; e < endpoints; e++) {
        ii->Pipes[e].PipeHandle = NULL;
    }
}

/* ------------------------------------------------------------------ */
/* SELECT_CONFIGURATION of a whole device                               */
/* ------------------------------------------------------------------ */

/*
 * The whole device's entries walked and judged, nothing changed: in
 * hcdCfgSelectOnceUrb's and hcdCfgSelectOnce's order, the first entry's
 * Length covering its fixed part (the dispatch serves a short header, so
 * that Length is what bounds it), the descriptor's bLength and wTotalLength
 * at least a configuration descriptor's 9 bytes (USB 2.0, 9.6.3), then each
 * entry while its fixed part lies inside the list's bound
 * (XhciPipeSelectListBytes; a shorter tail is not an entry, as today's
 * decode reads it): a Length short of its fixed part or past the bound, an
 * interface number of 32 or more, or an interface and alternate the
 * descriptor does not have (XhciPipeFindInterface over wTotalLength) is
 * REFUSED; a pipe capacity below the interface's endpoint count is
 * TOO_SMALL with that count. The walk stops at the first refusal. An
 * interface named again, and an entry with no pipe, are judged as any
 * other: the endpoints two entries name are the device layer's to refuse,
 * as the core refuses them today. The unconfigure (Config NULL) reads no
 * entry. Returns the verdict, also in s->Verdict.
 * IRQL: any; takes no lock and calls no kernel service.
 */
ULONG RdcuCfgpSelectWalk(PRDCU_CFGP_SELECT s)
{
    PRDCU_CFGP_IFACE_INFO ii;
    XHCI_PIPE_IFACE iface;
    ULONG fixed;
    ULONG off;
    ULONG capacity;

    s->Total = 0;
    s->ListBytes = 0;
    s->Count = 0;
    s->StopOffset = 0;
    s->Needed = 0;
    s->Endpoints = 0;
    s->Verdict = RDCU_CFGP_OK;
    if (s->Config == NULL) {
        return s->Verdict;
    }
    fixed = RDCU_CFGP_FIXED;
    ii = (PRDCU_CFGP_IFACE_INFO)s->List;
    if ((ULONG)ii->Length < fixed) {
        s->Verdict = RDCU_CFGP_REFUSED;
        return s->Verdict;
    }
    s->Total = (ULONG)s->Config[2] | ((ULONG)s->Config[3] << 8);
    if ((ULONG)s->Config[0] < XHCI_PIPE_CONFIG_BYTES ||
        s->Total < XHCI_PIPE_CONFIG_BYTES) {
        s->Verdict = RDCU_CFGP_REFUSED;
        return s->Verdict;
    }
    s->ListBytes = XhciPipeSelectListBytes(s->HeaderLength, s->ListOffset,
                                           (ULONG)ii->Length, fixed);
    off = 0;
    while (s->ListBytes - off >= fixed) {
        ii = (PRDCU_CFGP_IFACE_INFO)(s->List + off);
        s->StopOffset = off;
        if ((ULONG)ii->Length < fixed ||
            (ULONG)ii->Length > s->ListBytes - off ||
            (ULONG)ii->InterfaceNumber >= 32UL ||
            XhciPipeFindInterface(s->Config, s->Total,
                                  (ULONG)ii->InterfaceNumber,
                                  (ULONG)ii->AlternateSetting,
                                  &iface) != XHCI_PIPE_OK) {
            s->Verdict = RDCU_CFGP_REFUSED;
            return s->Verdict;
        }
        capacity = ((ULONG)ii->Length - fixed) / RDCU_CFGP_PIPE_BYTES;
        if (capacity < iface.EndpointCount) {
            s->Needed = iface.EndpointCount;
            s->Verdict = RDCU_CFGP_TOO_SMALL;
            return s->Verdict;
        }
        s->Count++;
        s->Endpoints += iface.EndpointCount;
        off += (ULONG)ii->Length;
    }
    s->StopOffset = off;
    return s->Verdict;
}

/* The sound entry at en->Index and en->Offset, its interface found again
 * in the client's descriptor; 0 past the last. IRQL: any; takes no lock
 * and calls no kernel service. */
static ULONG cfgpSelectAt(const RDCU_CFGP_SELECT *s, PRDCU_CFGP_ENTRY en)
{
    if (s->Config == NULL || en->Index >= s->Count) {
        return 0;
    }
    en->Info = (PRDCU_CFGP_IFACE_INFO)(s->List + en->Offset);
    return XhciPipeFindInterface(s->Config, s->Total,
                                 (ULONG)en->Info->InterfaceNumber,
                                 (ULONG)en->Info->AlternateSetting,
                                 &en->Iface) == XHCI_PIPE_OK;
}

/* The first sound entry, in the URB's order; 0 for none. IRQL: any; takes
 * no lock and calls no kernel service. */
ULONG RdcuCfgpSelectFirst(const RDCU_CFGP_SELECT *s, PRDCU_CFGP_ENTRY en)
{
    en->Index = 0;
    en->Offset = 0;
    en->Info = NULL;
    return cfgpSelectAt(s, en);
}

/* The sound entry after `en`; 0 past the last. IRQL: any; takes no lock
 * and calls no kernel service. */
ULONG RdcuCfgpSelectNext(const RDCU_CFGP_SELECT *s, PRDCU_CFGP_ENTRY en)
{
    if (en->Info == NULL) {
        return 0;
    }
    en->Offset += (ULONG)en->Info->Length;
    en->Index++;
    return cfgpSelectAt(s, en);
}

/* The sound entries' pairs for RdcuDevSelectConfig, in the URB's order:
 * interface, then alternate, two bytes an entry. 0 with nothing written
 * when `capacity` bytes cannot hold them all. IRQL: any; takes no lock and
 * calls no kernel service. */
ULONG RdcuCfgpSelectPairs(const RDCU_CFGP_SELECT *s, PUCHAR pairs,
                          ULONG capacity)
{
    RDCU_CFGP_ENTRY en;
    ULONG more;
    ULONG i;

    if (capacity / 2UL < s->Count) {
        return 0;
    }
    i = 0;
    for (more = RdcuCfgpSelectFirst(s, &en); more;
         more = RdcuCfgpSelectNext(s, &en)) {
        pairs[i] = en.Info->InterfaceNumber;
        pairs[i + 1] = en.Info->AlternateSetting;
        i += 2;
    }
    return 1;
}

/*
 * The answers written into the URB's entries. Every sound entry (all of
 * them once the walk passed, those before the refused one otherwise) has
 * its interface outputs, as today's core answers each entry its walk
 * passes; at DONE each also has its pipes' answers, `answers` consumed in
 * the entries' order and their endpoints' (at most `count`). A TOO_SMALL
 * entry's Length is raised to the size it needs. No pipe answer is written
 * at WALK or FAILED (question 1622: today a refusal answered the pipes
 * built before it, whose records were then freed). The unconfigure writes
 * no entry. IRQL: any; takes no lock and calls no kernel service.
 */
VOID RdcuCfgpSelectWrite(const RDCU_CFGP_SELECT *s, ULONG phase,
                         const RDCU_CFGP_ANSWER *answers, ULONG count)
{
    RDCU_CFGP_ENTRY en;
    ULONG more;
    ULONG k;
    ULONG e;

    if (s->Config == NULL) {
        return;
    }
    k = 0;
    for (more = RdcuCfgpSelectFirst(s, &en); more;
         more = RdcuCfgpSelectNext(s, &en)) {
        RdcuCfgpIfaceAnswer(en.Info, &en.Iface);
        if (phase != RDCU_CFGP_PHASE_DONE || s->Verdict != RDCU_CFGP_OK) {
            continue;
        }
        for (e = 0; e < en.Iface.EndpointCount && k < count; e++) {
            RdcuCfgpPipeAnswer(en.Info, e, &answers[k]);
            k++;
        }
    }
    if (s->Verdict == RDCU_CFGP_TOO_SMALL) {
        RdcuCfgpNeedLength((PRDCU_CFGP_IFACE_INFO)(s->List + s->StopOffset),
                           s->Needed);
    }
}

/* What becomes of the URB's ConfigurationHandle: written only after a
 * selection that succeeded, the device's for a configuration and NULL for
 * the unconfigure; kept otherwise, as today. IRQL: any; takes no lock and
 * calls no kernel service. */
ULONG RdcuCfgpSelectHandle(const RDCU_CFGP_SELECT *s, ULONG phase)
{
    if (phase != RDCU_CFGP_PHASE_DONE || s->Verdict != RDCU_CFGP_OK) {
        return RDCU_CFGP_HANDLE_KEEP;
    }
    return s->Config == NULL ? RDCU_CFGP_HANDLE_NULL : RDCU_CFGP_HANDLE_SET;
}

/* ------------------------------------------------------------------ */
/* SELECT_INTERFACE                                                     */
/* ------------------------------------------------------------------ */

/*
 * SELECT_INTERFACE's entry judged, nothing changed, in the order today's
 * host part and the core's hcdCfgSelectInterface judge it: the entry's
 * Length first and alone (XhciPipeSelectIfaceName: one short of the fixed
 * part REFUSED with nothing past it read); an interface of 32 or more, one
 * outside a function's mask, or an interface and alternate the selected
 * configuration does not have, REFUSED; a pipe capacity below the
 * endpoint count TOO_SMALL with that count. The configuration handle and
 * the configuration's presence are the caller's to check first. Returns
 * the verdict, also in s->Verdict.
 * IRQL: any; takes no lock and calls no kernel service.
 */
ULONG RdcuCfgpIfaceJudge(PRDCU_CFGP_IFSEL s)
{
    ULONG fixed;
    ULONG capacity;

    s->Length = 0;
    s->Number = 0;
    s->Alternate = 0;
    s->Needed = 0;
    s->Iface.EndpointCount = 0;
    s->Verdict = RDCU_CFGP_REFUSED;
    fixed = RDCU_CFGP_FIXED;
    if (XhciPipeSelectIfaceName((const UCHAR *)s->Info, fixed, &s->Length,
                                &s->Number, &s->Alternate) !=
        XHCI_PIPE_OK) {
        return s->Verdict;
    }
    if (s->Number >= 32UL ||
        (s->Function && (s->InterfaceMask & (1UL << s->Number)) == 0) ||
        XhciPipeFindInterface(s->Config, s->ConfigLength, s->Number,
                              s->Alternate, &s->Iface) != XHCI_PIPE_OK) {
        s->Iface.EndpointCount = 0;
        return s->Verdict;
    }
    capacity = (s->Length - fixed) / RDCU_CFGP_PIPE_BYTES;
    if (capacity < s->Iface.EndpointCount) {
        s->Needed = s->Iface.EndpointCount;
        s->Verdict = RDCU_CFGP_TOO_SMALL;
        return s->Verdict;
    }
    s->Verdict = RDCU_CFGP_OK;
    return s->Verdict;
}

/*
 * SELECT_INTERFACE's answers written, as today: at WALK a TOO_SMALL
 * entry's needed Length and nothing else (a REFUSED one is left as it
 * came); at CLEAR, an entry judged sound, the handles of its alternate's
 * endpoints written NULL before anything can fail, as the core clears them
 * today; at FAILED nothing more; at DONE its pipes' answers (`answers` in
 * the alternate's endpoint order, at most `count`) and the interface's
 * outputs. IRQL: any; takes no lock and calls no kernel service.
 */
VOID RdcuCfgpIfaceWrite(const RDCU_CFGP_IFSEL *s, ULONG phase,
                        const RDCU_CFGP_ANSWER *answers, ULONG count)
{
    ULONG e;

    if (s->Verdict == RDCU_CFGP_TOO_SMALL) {
        RdcuCfgpNeedLength(s->Info, s->Needed);
        return;
    }
    if (s->Verdict != RDCU_CFGP_OK) {
        return;
    }
    if (phase == RDCU_CFGP_PHASE_CLEAR) {
        RdcuCfgpClearHandles(s->Info, s->Iface.EndpointCount);
    } else if (phase == RDCU_CFGP_PHASE_DONE) {
        RdcuCfgpClearHandles(s->Info, s->Iface.EndpointCount);
        for (e = 0; e < s->Iface.EndpointCount && e < count; e++) {
            RdcuCfgpPipeAnswer(s->Info, e, &answers[e]);
        }
        RdcuCfgpIfaceAnswer(s->Info, &s->Iface);
    }
}

/* ------------------------------------------------------------------ */
/* A port reset's notes (design record 0060, section 17.3)              */
/* ------------------------------------------------------------------ */

/* Whether the bytes at `offset` of the configuration descriptor `config`
 * (`length` bytes) are an endpoint descriptor of `address`: a pipe's
 * descriptor offset noted at its open, checked again before a port
 * reset's Restore names it. IRQL: any; takes no lock and calls no kernel
 * service. */
ULONG RdcuCfgpEndpointAt(const UCHAR *config, ULONG length, ULONG offset,
                         ULONG address)
{
    if (config == NULL || offset < XHCI_PIPE_CONFIG_BYTES ||
        offset > length || length - offset < 7UL) {
        return 0;
    }
    return config[offset] >= 7 && config[offset + 1] == 5 &&
           (ULONG)config[offset + 2] == address;
}

/* The offset of interface `number`'s endpoint descriptor of `address` in
 * `config`: at `alternate` first, the alternate its interface is at, and
 * otherwise at the first alternate that has it (a pipe a function's
 * select made, or a pair at another alternate than its interface's last),
 * which RdcuPipeOpen takes as it takes any descriptor of the endpoint's
 * address (rdc-usb-core's record 0071, section 3.2). RDCU_CFGP_OK with
 * *offset, else RDCU_CFGP_REFUSED. IRQL: any; takes no lock and calls no
 * kernel service. */
ULONG RdcuCfgpEndpointOffset(const UCHAR *config, ULONG length,
                             ULONG number, ULONG alternate, ULONG address,
                             PULONG offset)
{
    XHCI_PIPE_IFACE iface;
    ULONG alt;
    ULONG pass;
    ULONG e;

    for (pass = 0; pass < 257UL; pass++) {
        alt = pass == 0 ? alternate : pass - 1;
        if (pass != 0 && alt == alternate) {
            continue;
        }
        if (XhciPipeFindInterface(config, length, number, alt, &iface) !=
            XHCI_PIPE_OK) {
            continue;
        }
        for (e = 0; e < iface.EndpointCount; e++) {
            if ((ULONG)config[iface.EndpointOffset[e] + 2] == address) {
                *offset = iface.EndpointOffset[e];
                return RDCU_CFGP_OK;
            }
        }
    }
    return RDCU_CFGP_REFUSED;
}

/* A pipe's endpoint descriptor for a port reset's notes, in this order:
 * the one of `address` in interface `number` at the alternate it is at
 * now; else the one noted at this driver's last open of the pipe
 * (`noted`, 0 for none) where it still is an endpoint descriptor of that
 * address, which keeps a pair's endpoint at another alternate than its
 * interface's last; else the first alternate's that has it. The selected
 * alternate comes first because a function's select replaces a pipe's
 * record without this driver's open, so a noted offset of an alternate no
 * longer selected names a descriptor no selection reserves.
 * RDCU_CFGP_OK with *offset, else RDCU_CFGP_REFUSED. IRQL: any; takes no
 * lock and calls no kernel service. */
ULONG RdcuCfgpPipeDescriptor(const UCHAR *config, ULONG length,
                             ULONG number, ULONG alternate, ULONG address,
                             ULONG noted, PULONG offset)
{
    XHCI_PIPE_IFACE iface;
    ULONG e;

    if (XhciPipeFindInterface(config, length, number, alternate, &iface) ==
        XHCI_PIPE_OK) {
        for (e = 0; e < iface.EndpointCount; e++) {
            if ((ULONG)config[iface.EndpointOffset[e] + 2] == address) {
                *offset = iface.EndpointOffset[e];
                return RDCU_CFGP_OK;
            }
        }
    }
    if (noted != 0 && RdcuCfgpEndpointAt(config, length, noted, address)) {
        *offset = noted;
        return RDCU_CFGP_OK;
    }
    return RdcuCfgpEndpointOffset(config, length, number, alternate, address,
                                  offset);
}
