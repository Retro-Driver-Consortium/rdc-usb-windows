/*
 * rdcu_hcd_cfgpure.h - the walk and judgement of a SELECT_CONFIGURATION's
 * and a SELECT_INTERFACE's interface entries, and the writing of their
 * answers, for rdcuxhci.sys's handlers on the device layer's entries
 * (design record 0060, section 17.2; question 1621). The walk judges every
 * entry before anything is changed (question 1622), over the core's pure
 * helpers of xhci_pipe.h; the kernel side (rdcu_hcd_cfg.c) then makes the
 * device layer's calls (RdcuDevSelectConfig, RdcuDevSelectAlt,
 * RdcuPipeOpen) and has this unit write what they answered.
 *
 * Built into the image and into the host suite (tests/host/test_cfgpure.c),
 * so it calls no kernel service and includes no kit header: the URB's
 * interface and pipe entries are laid out here in this unit's own types,
 * the same layout as the kits' USBD_INTERFACE_INFORMATION and
 * USBD_PIPE_INFORMATION (Windows 2000 DDK inc\usbdi.h), which the kernel
 * side asserts member by member and the suite holds on x86 and amd64.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#ifndef RDCU_HCD_CFGPURE_H
#define RDCU_HCD_CFGPURE_H

#include "xhci_pipe.h"

/* ------------------------------------------------------------------ */
/* The URB's entries, as the kits lay them out                         */
/* ------------------------------------------------------------------ */

/* USBD_PIPE_INFORMATION: 20 bytes on x86, 24 on amd64. PipeType is the
 * kits' USBD_PIPE_TYPE, an enumeration, 32 bits on both. */
typedef struct _RDCU_CFGP_PIPE_INFO {
    USHORT MaximumPacketSize;
    UCHAR EndpointAddress;
    UCHAR Interval;
    ULONG PipeType;
    PVOID PipeHandle;
    ULONG MaximumTransferSize;
    ULONG PipeFlags;
} RDCU_CFGP_PIPE_INFO, *PRDCU_CFGP_PIPE_INFO;

/* USBD_INTERFACE_INFORMATION: its pipes at 16 on x86, 24 on amd64. */
typedef struct _RDCU_CFGP_IFACE_INFO {
    USHORT Length;
    UCHAR InterfaceNumber;
    UCHAR AlternateSetting;
    UCHAR Class;
    UCHAR SubClass;
    UCHAR Protocol;
    UCHAR Reserved;
    PVOID InterfaceHandle;
    ULONG NumberOfPipes;
    RDCU_CFGP_PIPE_INFO Pipes[1];
} RDCU_CFGP_IFACE_INFO, *PRDCU_CFGP_IFACE_INFO;

/* The bytes of an entry before its pipes, and of one pipe. */
#define RDCU_CFGP_FIXED \
    XHCI_FIELD_OFFSET(RDCU_CFGP_IFACE_INFO, Pipes)
#define RDCU_CFGP_PIPE_BYTES ((ULONG)sizeof(RDCU_CFGP_PIPE_INFO))

/* The interface handle a client is given: an opaque nonzero cookie of the
 * interface's number, as rdcu_hcd_cfg.c has always answered it. */
#define RDCU_CFGP_IFACE_COOKIE(n) \
    ((PVOID)(ULONG_PTR)(0x48430000UL | (ULONG)(n)))

/* ------------------------------------------------------------------ */
/* Verdicts and phases                                                  */
/* ------------------------------------------------------------------ */

/* The walk's verdict. REFUSED is USBD INVALID_PARAMETER and TOO_SMALL
 * BUFFER_TOO_SMALL (RdcuCfgpUsbd), each before anything is changed. */
#define RDCU_CFGP_OK                0UL
#define RDCU_CFGP_REFUSED           1UL
#define RDCU_CFGP_TOO_SMALL         2UL

/* The USBD statuses of the verdicts, as the core's xhci_rec.h and
 * xhci_xfer.h define them (HCD_USBD_INVALID_PARAMETER,
 * HCD_USBD_BUFFER_TOO_SMALL, XHCI_USBD_STATUS_SUCCESS); rdcu_hcd_cfg.c
 * asserts each equal to the core's. */
#define RDCU_CFGP_USBD_SUCCESS              ((LONG)0x00000000L)
#define RDCU_CFGP_USBD_INVALID_PARAMETER    ((LONG)0x80000300L)
#define RDCU_CFGP_USBD_BUFFER_TOO_SMALL     ((LONG)0xC0003000L)

/* What a write follows. WALK: the walk's own refusal, nothing called.
 * CLEAR: a SELECT_INTERFACE judged sound, before the device layer's call.
 * FAILED: the device layer's call, or an open after it, failed. DONE: the
 * selection and every open succeeded. */
#define RDCU_CFGP_PHASE_WALK        0UL
#define RDCU_CFGP_PHASE_CLEAR       1UL
#define RDCU_CFGP_PHASE_FAILED      2UL
#define RDCU_CFGP_PHASE_DONE        3UL

/* What becomes of SELECT_CONFIGURATION's ConfigurationHandle. */
#define RDCU_CFGP_HANDLE_KEEP       0UL
#define RDCU_CFGP_HANDLE_NULL       1UL
#define RDCU_CFGP_HANDLE_SET        2UL

/* One pipe's answer, from the record RdcuPipeOpen took (RdcuXhciPipe). */
typedef struct _RDCU_CFGP_ANSWER {
    ULONG MaxPacketSize;
    ULONG Address;
    ULONG Interval;
    ULONG Type;
    PVOID Handle;
} RDCU_CFGP_ANSWER, *PRDCU_CFGP_ANSWER;

/* The USBD status of a verdict; any other value INVALID_PARAMETER. */
LONG RdcuCfgpUsbd(ULONG verdict);

/* ------------------------------------------------------------------ */
/* SELECT_CONFIGURATION of a whole device                               */
/* ------------------------------------------------------------------ */

typedef struct _RDCU_CFGP_SELECT {
    /* In. Config: the client's configuration descriptor, NULL for the
     * unconfigure. List: the URB's first interface entry (its Interface
     * member). HeaderLength: UrbHeader.Length. ListOffset: the entry's
     * offset in the URB (FIELD_OFFSET of Interface). */
    const UCHAR *Config;
    PUCHAR List;
    ULONG HeaderLength;
    ULONG ListOffset;
    /* Out, from RdcuCfgpSelectWalk. Total: the descriptor's wTotalLength,
     * the length given to RdcuDevSelectConfig. ListBytes: the list's bound
     * (XhciPipeSelectListBytes). Count: the entries judged sound, in the
     * URB's order; on a refusal the refused entry is the next, at
     * StopOffset from List. Needed: a TOO_SMALL entry's endpoint count.
     * Endpoints: the endpoints the sound entries name. */
    ULONG Total;
    ULONG ListBytes;
    ULONG Count;
    ULONG StopOffset;
    ULONG Needed;
    ULONG Endpoints;
    ULONG Verdict;
} RDCU_CFGP_SELECT, *PRDCU_CFGP_SELECT;

/* One sound entry, by RdcuCfgpSelectFirst and RdcuCfgpSelectNext: its
 * index, its offset from List, the entry itself and its interface in the
 * client's descriptor (XhciPipeFindInterface: the endpoint descriptors'
 * offsets, which RdcuDevInfo's Config holds at the same offsets). */
typedef struct _RDCU_CFGP_ENTRY {
    ULONG Index;
    ULONG Offset;
    PRDCU_CFGP_IFACE_INFO Info;
    XHCI_PIPE_IFACE Iface;
} RDCU_CFGP_ENTRY, *PRDCU_CFGP_ENTRY;

ULONG RdcuCfgpSelectWalk(PRDCU_CFGP_SELECT s);
ULONG RdcuCfgpSelectFirst(const RDCU_CFGP_SELECT *s, PRDCU_CFGP_ENTRY en);
ULONG RdcuCfgpSelectNext(const RDCU_CFGP_SELECT *s, PRDCU_CFGP_ENTRY en);
ULONG RdcuCfgpSelectPairs(const RDCU_CFGP_SELECT *s, PUCHAR pairs,
                          ULONG capacity);
VOID RdcuCfgpSelectWrite(const RDCU_CFGP_SELECT *s, ULONG phase,
                         const RDCU_CFGP_ANSWER *answers, ULONG count);
ULONG RdcuCfgpSelectHandle(const RDCU_CFGP_SELECT *s, ULONG phase);

/* ------------------------------------------------------------------ */
/* SELECT_INTERFACE                                                     */
/* ------------------------------------------------------------------ */

typedef struct _RDCU_CFGP_IFSEL {
    /* In. Info: the URB's Interface. Config and ConfigLength: the
     * configuration selected (RdcuDevInfo's Config). Function and
     * InterfaceMask: a function PDO's, its interfaces' mask. */
    PRDCU_CFGP_IFACE_INFO Info;
    const UCHAR *Config;
    ULONG ConfigLength;
    ULONG Function;
    ULONG InterfaceMask;
    /* Out, from RdcuCfgpIfaceJudge. Length: the entry's Length, read
     * first; Number and Alternate only once it covers the fixed part.
     * Iface: the interface found. Needed: a TOO_SMALL entry's endpoint
     * count. */
    ULONG Length;
    ULONG Number;
    ULONG Alternate;
    XHCI_PIPE_IFACE Iface;
    ULONG Needed;
    ULONG Verdict;
} RDCU_CFGP_IFSEL, *PRDCU_CFGP_IFSEL;

ULONG RdcuCfgpIfaceJudge(PRDCU_CFGP_IFSEL s);
VOID RdcuCfgpIfaceWrite(const RDCU_CFGP_IFSEL *s, ULONG phase,
                        const RDCU_CFGP_ANSWER *answers, ULONG count);

/* ------------------------------------------------------------------ */
/* The answers' writers, one entry at a time                            */
/* ------------------------------------------------------------------ */

VOID RdcuCfgpIfaceAnswer(PRDCU_CFGP_IFACE_INFO ii,
                         const XHCI_PIPE_IFACE *iface);
VOID RdcuCfgpPipeAnswer(PRDCU_CFGP_IFACE_INFO ii, ULONG e,
                        const RDCU_CFGP_ANSWER *a);
VOID RdcuCfgpNeedLength(PRDCU_CFGP_IFACE_INFO ii, ULONG endpoints);
VOID RdcuCfgpClearHandles(PRDCU_CFGP_IFACE_INFO ii, ULONG endpoints);

/* ------------------------------------------------------------------ */
/* A port reset's notes (section 17.3)                                  */
/* ------------------------------------------------------------------ */

ULONG RdcuCfgpEndpointOffset(const UCHAR *config, ULONG length,
                             ULONG number, ULONG alternate, ULONG address,
                             PULONG offset);
ULONG RdcuCfgpEndpointAt(const UCHAR *config, ULONG length, ULONG offset,
                         ULONG address);
ULONG RdcuCfgpPipeDescriptor(const UCHAR *config, ULONG length,
                             ULONG number, ULONG alternate, ULONG address,
                             ULONG noted, PULONG offset);

#endif /* RDCU_HCD_CFGPURE_H */
