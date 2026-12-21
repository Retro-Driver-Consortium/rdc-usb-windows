/*
 * rdcu_tr_wcm.h - the USB Tree's device walk on Windows NT 3.1 to 4.0 and
 * Windows 95, the pure half (design record 0065, section 4): rdc-winwdm's
 * list of the devices it hosts, read from WDMHOST.SYS's tree text
 * (WH_IOCTL_TREE) on NT or from WINWDM.386's gateway records
 * (WK_GATE_NODES) on Windows 95, made into a tree with a root of its own,
 * each node's status as the configuration manager would give it, its
 * driver keys on NT, and stable handles across readings.
 * rdcu_tr_wcmw.c makes the calls and answers the Tree's configuration
 * manager routines from this. No Windows call: tests/host/test_trwcm.c
 * links it. C89.
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef RDCU_TR_WCM_H
#define RDCU_TR_WCM_H

#include <stddef.h>

#define TR_WCM_MAX          256     /* nodes of one reading, the root's included */
#define TR_WCM_NSLOTS        1024    /* distinct ids given a handle in one run   */
#define TR_WCM_ID           200     /* an id with its NUL (WK_GATE_ID_CHARS)     */
#define TR_WCM_SVC          64
#define TR_WCM_INST         64
#define TR_WCM_DEPTH        64      /* the deepest line the tree text is read to */
#define TR_WCM_KEYS         (TR_WCM_DEPTH + 2) /* a node's driver key forms   */
#define TR_WCM_KEY          160     /* the host's KeyPath, WCHARs               */

#define TR_WCM_ROOT_ID      "HTREE\\ROOT\\0"

/* The node's state, read from either list. */
#define TR_WCM_ST_STARTED   1
#define TR_WCM_ST_IDLE      2       /* added, stopped, not started           */
#define TR_WCM_ST_FAILED    3
#define TR_WCM_ST_NODRIVER  4
#define TR_WCM_ST_GONE      5       /* surprise, removed: left out           */
#define TR_WCM_ST_ROOT      6

/* The configuration manager's status bits and problems the Tree reads
 * (cfg.h). */
#define TR_WCM_DN_DRIVER_LOADED 0x00000002UL
#define TR_WCM_DN_STARTED       0x00000008UL
#define TR_WCM_DN_HAS_PROBLEM   0x00000400UL
#define TR_WCM_DN_REMOVABLE     0x00004000UL
#define TR_WCM_PROB_FAILED_START   10UL
#define TR_WCM_PROB_FAILED_INSTALL 28UL

/* WK_GATE_NODES's answer (rdc-winwdm src/include/wk_gate.h): a header of
 * two words, Count and Needed, then Count records of State, Flags, the
 * device id and the parent's id, each id WK_GATE_ID_CHARS bytes. */
#define TR_WK_HDR_BYTES     8UL
#define TR_WK_NODE_BYTES    (8UL + 2UL * TR_WCM_ID)
#define TR_WK_NODE_REMOVABLE 0x00000001UL
/* rdc-winwdm's design record 0034 (wk_gate.h, wkdevcap.h): the node's
 * CM_DEVCAP_ word in bits 8 to 17 where bit 1 says it was read. */
#define TR_WK_NODE_CAPS     0x00000002UL
#define TR_WK_NODE_DEVCAP_SHIFT 8
#define TR_WK_NODE_DEVCAP_MASK 0x000003FFUL

typedef struct _TR_WCM_NODE {
    int Parent;             /* index; -1 for the root                    */
    int Child;              /* first child, -1                           */
    int Sibling;            /* next sibling, -1                          */
    int Slot;               /* its handle less one                       */
    unsigned long Number;   /* the host's node number (NT)               */
    int State;              /* TR_WCM_ST_*                               */
    int Removable;          /* Windows 95: WK_GATE_NODE_REMOVABLE         */
    char Id[TR_WCM_ID];     /* the instance path the Tree is given        */
    char DevId[TR_WCM_ID];  /* the device id as the list gives it         */
    char ParentId[TR_WCM_ID]; /* Windows 95: the parent's, "" none        */
    char Inst[TR_WCM_INST];
    char PciKey[TR_WCM_INST];
    char Service[TR_WCM_SVC]; /* "" where the node has no function driver */
    char Class[32];         /* NT: class:, "" where the line has none    */
    char Guid[40];          /* NT: guid:                                 */
    int HasCaps;            /* caps: (NT) or WK_GATE_NODE_CAPS (95) read */
    unsigned long Caps;     /* ... the CM_DEVCAP_ word                   */
    int NHash;              /* NT: its driver key forms                  */
    unsigned long Hash[TR_WCM_KEYS]; /* ... each one's WhKeyHash          */
} TR_WCM_NODE;

/* The handles: each id seen in this run keeps one slot, so a handle the
 * Tree holds names the same device across readings. */
typedef struct _TR_WCM_SLOTS {
    int Count;
    char Id[TR_WCM_NSLOTS][TR_WCM_ID];
    int Node[TR_WCM_NSLOTS];     /* its index in the current reading, -1    */
} TR_WCM_SLOTS;

typedef struct _TR_WCM {
    TR_WCM_NODE N[TR_WCM_MAX];
    int Count;
    int Bad;                    /* lines or records not read, nodes dropped */
    int Nt;
} TR_WCM;

/* Controller inventory (rdc-winwdm wkhostinv.h, V1) can resolve a PCI
 * object number to its location on hosts with location-based keys. */
#define TR_WCM_INV_PREFIX   32UL
#define TR_WCM_INV_LIMIT    (128UL * 1024UL)
unsigned long tr_wcm_inventory_size(const unsigned char *data, size_t len);
/* Probe returns 1 for present, 0 for confirmed absent, -1 otherwise. */
typedef int (*TR_WCM_KEY_PROBE)(const char *key);
void tr_wcm_pci_keys(TR_WCM *w, const unsigned char *data, size_t len,
                     TR_WCM_KEY_PROBE probe);
int tr_wcm_pci_key_ok(const char *key);

/* An empty reading with the root alone. */
void tr_wcm_reset(TR_WCM *w, int nt);

/* WH_IOCTL_TREE's text, len bytes (no NUL needed); cut when the answer
 * filled the buffer. Returns the nodes read, the root's not counted. */
int tr_wcm_parse_tree(TR_WCM *w, const char *text, size_t len, int cut);

/* WK_GATE_NODES's answer, len bytes. Returns the nodes read, or -1 when
 * the header does not hold. */
int tr_wcm_parse_nodes(TR_WCM *w, const unsigned char *buf, size_t len);

/* Each node's handle from s, after a parse; nodes of an earlier reading
 * no longer present are unmapped. A handle is never given to another id:
 * when s is full a new node gets none (Slot -1) and w->Bad counts it. */
void tr_wcm_slots(TR_WCM *w, TR_WCM_SLOTS *s);

/* The index a handle names in the current reading, -1. */
int tr_wcm_index(const TR_WCM *w, const TR_WCM_SLOTS *s, unsigned long dn);

/* The index of the node with id, without case, -1. */
int tr_wcm_find(const TR_WCM *w, const char *id);

/* The status and problem the configuration manager would give. */
unsigned long tr_wcm_status(const TR_WCM_NODE *n, unsigned long *problem);

/* FNV-1a of text, letters a to z folded to upper case, as rdc-winwdm's
 * WhKeyHash over the same characters. */
unsigned long tr_wcm_hash(const char *text);

/* Node i's driver key form k into out (TR_WCM_KEY bytes), as rdc-winwdm's
 * childKey makes it: 0 its unique form, k >= 1 the form hashed over its
 * parent's form k - 1. A PCI root has its resolved location key, or its
 * instance as a hint for interface matching. 1, or 0 past its forms. */
int tr_wcm_key(const TR_WCM *w, int i, int k, char *out);

/* 1 when key is one of node i's driver key forms (NT), without case. */
int tr_wcm_key_is(const TR_WCM *w, int i, const char *key);

/* The one node key is a form of, -1 when none is or more than one is. */
int tr_wcm_key_owner(const TR_WCM *w, const char *key);

/* The configuration manager's answer for a removal when WDMHOST cannot be
 * opened for it (err the open's GetLastError): CR_ACCESS_DENIED for
 * ERROR_ACCESS_DENIED, the account may not write to the host, so the Tree
 * says to run it as an administrator; CR_FAILURE otherwise. */
unsigned long tr_wcm_open_cr(unsigned long err);

/* Node i's compatible ids as a multi-string into out (both NULs within
 * cap); returns the bytes written, 0 when it has none. */
size_t tr_wcm_compat(const TR_WCM *w, int i, char *out, size_t cap);

#endif /* RDCU_TR_WCM_H */
