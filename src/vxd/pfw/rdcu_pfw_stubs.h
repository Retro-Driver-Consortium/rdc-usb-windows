/* Resident Windows 95 callback forwarding ABI (record 0267).
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_PFW_STUBS_H
#define RDCU_PFW_STUBS_H

#if defined(__WATCOMC__) || defined(_MSC_VER)
#define PFW_STDCALL __stdcall
#elif defined(__GNUC__) && defined(__i386__)
#define PFW_STDCALL __attribute__((stdcall))
#else
#define PFW_STDCALL
#endif

#define PFW_STUB_MAGIC   0x31425453UL  /* 'STB1' */
#define PFW_STUB_VERSION 1UL
#define PFW_STUB_SLOTS   4U

/* The argument types and stack convention match rdcu_cmnet.h. The VxD
 * only forwards the opaque stats pointer and needs no WDM declarations. */
struct _XHCI_CM_NET_STATS;
typedef void (PFW_STDCALL PFW_LINK_CHANGE)(void *, unsigned char);
typedef void (PFW_STDCALL PFW_RECEIVE)(void *, const void *, unsigned long, unsigned long);
typedef void (PFW_STDCALL PFW_TX_DONE)(void *, unsigned long);
typedef void (PFW_STDCALL PFW_STATS)(void *, struct _XHCI_CM_NET_STATS *);
#ifdef __WATCOMC__
#pragma aux (__stdcall) PFW_LINK_CHANGE;
#pragma aux (__stdcall) PFW_RECEIVE;
#pragma aux (__stdcall) PFW_TX_DONE;
#pragma aux (__stdcall) PFW_STATS;
#endif

typedef struct {
    PFW_LINK_CHANGE *LinkChange;
    PFW_RECEIVE *Receive;
    PFW_TX_DONE *TxDone;
    PFW_STATS *Stats;
} PFW_CALLBACKS;

typedef struct {
    volatile unsigned long Attached;
    volatile unsigned long Active;
    PFW_CALLBACKS Real;
    void *RealContext;
} PFW_STUB_SLOT;

typedef struct {
    unsigned long Magic;
    unsigned long Version;
    unsigned long Size;
    PFW_CALLBACKS Entry;
    PFW_STUB_SLOT Slot[PFW_STUB_SLOTS];
} PFW_STUBS;

#endif
