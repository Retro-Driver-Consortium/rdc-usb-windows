/*
 * rdcu_tr_wcm.c - the USB Tree's device walk on Windows NT 3.1 to 4.0 and
 * Windows 95, the pure half (design record 0065, section 4). See
 * rdcu_tr_wcm.h.
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <stdio.h>
#include <string.h>
#include "rdcu_tr_wcm.h"

static int wcm_upper(int c)
{
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

static int wcm_eq(const char *a, const char *b)
{
    while (*a != '\0' && wcm_upper((unsigned char)*a) == wcm_upper((unsigned char)*b)) {
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

/* src into dst of cap bytes, cut to fit, always ended. */
static void wcm_copy(char *dst, const char *src, size_t n, size_t cap)
{
    if (cap == 0) {
        return;
    }
    if (n > cap - 1) {
        n = cap - 1;
    }
    memcpy(dst, src, n);
    dst[n] = '\0';
}

/* Appends src to dst within cap, as the host's WhWcsAppend: what does not
 * fit is left off. */
static void wcm_cat(char *dst, const char *src, size_t cap)
{
    size_t n = strlen(dst);

    if (n + 1 < cap) {
        wcm_copy(dst + n, src, strlen(src), cap - n);
    }
}

/* WhIdKeyName: '\' becomes '#'. */
static void wcm_keyname(char *dst, const char *id, size_t cap)
{
    size_t n = 0;

    while (*id != '\0' && n + 1 < cap) {
        dst[n++] = *id == '\\' ? '#' : *id;
        id++;
    }
    dst[n] = '\0';
}

unsigned long tr_wcm_hash(const char *text)
{
    unsigned long h = 2166136261UL;

    while (text != NULL && *text != '\0') {
        h ^= (unsigned long)wcm_upper((unsigned char)*text);
        h = (h * 16777619UL) & 0xFFFFFFFFUL;
        text++;
    }
    return h;
}

unsigned long tr_wcm_open_cr(unsigned long err)
{
    return err == 5UL ? 0x33UL : 0x13UL;    /* ERROR_ACCESS_DENIED: CR_ACCESS_DENIED, else CR_FAILURE */
}

void tr_wcm_reset(TR_WCM *w, int nt)
{
    TR_WCM_NODE *r = &w->N[0];

    w->Count = 1;
    w->Bad = 0;
    w->Nt = nt;
    memset(r, 0, sizeof(*r));
    r->Parent = -1;
    r->Child = -1;
    r->Sibling = -1;
    r->Slot = -1;
    r->State = TR_WCM_ST_ROOT;
    strcpy(r->Id, TR_WCM_ROOT_ID);
    strcpy(r->DevId, TR_WCM_ROOT_ID);
}

static TR_WCM_NODE *wcm_new(TR_WCM *w)
{
    TR_WCM_NODE *n;

    if (w->Count >= TR_WCM_MAX) {
        w->Bad++;
        return NULL;
    }
    n = &w->N[w->Count++];
    memset(n, 0, sizeof(*n));
    n->Parent = -1;
    n->Child = -1;
    n->Sibling = -1;
    n->Slot = -1;
    return n;
}

/* Links node i under parent p, after its last child, so the order of the
 * list is kept. */
static void wcm_link(TR_WCM *w, int i, int p)
{
    int c;

    w->N[i].Parent = p;
    if (w->N[p].Child < 0) {
        w->N[p].Child = i;
        return;
    }
    for (c = w->N[p].Child; w->N[c].Sibling >= 0; c = w->N[c].Sibling) {
    }
    w->N[c].Sibling = i;
}

/* ------------------------------------------------------------- NT's text */

static int wcm_state_nt(const char *s, size_t n)
{
    static const struct { const char *Name; int State; } t[] = {
        { "added", TR_WCM_ST_IDLE }, { "started", TR_WCM_ST_STARTED },
        { "stopped", TR_WCM_ST_IDLE }, { "surprise", TR_WCM_ST_GONE },
        { "removed", TR_WCM_ST_GONE }, { "failed", TR_WCM_ST_FAILED },
        { "no-driver", TR_WCM_ST_NODRIVER }
    };
    size_t i;

    for (i = 0; i < sizeof(t) / sizeof(t[0]); i++) {
        if (strlen(t[i].Name) == n && strncmp(t[i].Name, s, n) == 0) {
            return t[i].State;
        }
    }
    return 0;
}

/* The next blank-separated word of [*p, end): its start and length; 0 at
 * the end. */
static size_t wcm_word(const char **p, const char *end, const char **word)
{
    const char *s = *p;
    const char *e;

    while (s < end && *s == ' ') {
        s++;
    }
    e = s;
    while (e < end && *e != ' ') {
        e++;
    }
    *word = s;
    *p = e;
    return (size_t)(e - s);
}

/* The driver keys of child i (design record 0065, section 4; rdc-winwdm's
 * childKey): its device id and instance id as key names, with or without
 * its parent's key's hash, for each key the parent may have; a PCI node of
 * the host (a root of its tree) has a location key when resolved. */
static void wcm_keys(TR_WCM *w, int i)
{
    TR_WCM_NODE *n = &w->N[i];
    char key[TR_WCM_KEY];
    int k;

    n->NHash = 0;
    if (n->Parent > 0 && w->N[n->Parent].NHash + 1 > TR_WCM_KEYS) {
        /* deeper than the parser takes: not reached */
        w->Bad++;
        return;
    }
    for (k = 0; tr_wcm_key(w, i, k, key); k++) {
        n->Hash[k] = tr_wcm_hash(key);
        n->NHash = k + 1;
    }
}

int tr_wcm_key(const TR_WCM *w, int i, int k, char *out)
{
    const TR_WCM_NODE *n;
    char part[TR_WCM_KEY];
    char hex[12];
    unsigned long h;
    int d;

    out[0] = '\0';
    if (i <= 0 || i >= w->Count || k < 0) {
        return 0;
    }
    n = &w->N[i];
    if (n->Parent <= 0) {
        const char *key = n->PciKey[0] != '\0' ? n->PciKey : n->Inst;
        if (k != 0) {
            return 0;
        }
        wcm_copy(out, key, strlen(key), TR_WCM_KEY);
        return 1;
    }
    if (k > w->N[n->Parent].NHash) {
        return 0;
    }
    wcm_keyname(out, n->DevId, TR_WCM_KEY);
    wcm_cat(out, "#", TR_WCM_KEY);
    if (k > 0) {
        h = w->N[n->Parent].Hash[k - 1];
        for (d = 7; d >= 0; d--) {
            hex[d] = "0123456789ABCDEF"[h & 15UL];
            h >>= 4;
        }
        hex[8] = '&';
        hex[9] = '\0';
        wcm_cat(out, hex, TR_WCM_KEY);
    }
    wcm_keyname(part, n->Inst, sizeof(part));
    wcm_cat(out, part, TR_WCM_KEY);
    return 1;
}

/* One line of WhTreeText: "<2 blanks a depth><number> <state> <service|->
 * [lower:<s>]... [upper:<s>]... [(removal held)] <device id>
 * [[<instance>]] [<name>]". Returns 1 and fills the fields, else 0. */
static int wcm_line(const char *s, const char *end, int *depth,
                    unsigned long *number, int *state, const char **svc,
                    size_t *svcLen, const char **id, size_t *idLen,
                    const char **inst, size_t *instLen, const char **rest)
{
    const char *p = s;
    const char *word;
    size_t n;
    size_t blanks = 0;
    unsigned long v = 0;
    size_t i;

    while (p < end && *p == ' ') {
        p++;
        blanks++;
    }
    if (blanks % 2 != 0) {
        return 0;
    }
    *depth = (int)(blanks / 2);
    n = wcm_word(&p, end, &word);
    if (n == 0 || n > 9) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        if (word[i] < '0' || word[i] > '9') {
            return 0;
        }
        v = v * 10UL + (unsigned long)(word[i] - '0');
    }
    *number = v;
    n = wcm_word(&p, end, &word);
    *state = wcm_state_nt(word, n);
    if (*state == 0) {
        return 0;
    }
    *svcLen = wcm_word(&p, end, svc);
    if (*svcLen == 0) {
        return 0;
    }
    if (*svcLen == 1 && **svc == '-') {
        *svcLen = 0;
    }
    for (;;) {
        n = wcm_word(&p, end, &word);
        if (n == 0) {
            return 0;
        }
        if ((n > 6 && strncmp(word, "lower:", 6) == 0) ||
            (n > 6 && strncmp(word, "upper:", 6) == 0)) {
            continue;
        }
        if (n == 8 && strncmp(word, "(removal", 8) == 0) {
            n = wcm_word(&p, end, &word);
            if (n != 5 || strncmp(word, "held)", 5) != 0) {
                return 0;
            }
            continue;
        }
        break;
    }
    *id = word;
    *idLen = n;
    *inst = NULL;
    *instLen = 0;
    while (p < end && *p == ' ') {
        p++;
    }
    if (p < end && *p == '[') {
        const char *q = p + 1;
        while (q < end && !(*q == ']' && (q + 1 == end || q[1] == ' '))) {
            q++;
        }
        if (q >= end) {
            return 0;
        }
        *inst = p + 1;
        *instLen = (size_t)(q - (p + 1));
        p = q + 1;
    }
    *rest = p;
    return 1;
}

/* What follows the instance id (rdc-winwdm's design record 0034): the PDO
 * name, a word that begins with a backslash, then words key:value, each
 * only where the node has a value; class:, guid: and caps: are read, any
 * other word (the PDO name among them) is passed over. A caps: that is
 * not eight hexadecimal digits is not taken. */
static void wcm_fields(TR_WCM_NODE *n, const char *p, const char *end)
{
    const char *word;
    size_t len;

    for (;;) {
        len = wcm_word(&p, end, &word);
        if (len == 0) {
            return;
        }
        if (len > 6 && strncmp(word, "class:", 6) == 0) {
            wcm_copy(n->Class, word + 6, len - 6, sizeof(n->Class));
        } else if (len > 5 && strncmp(word, "guid:", 5) == 0) {
            wcm_copy(n->Guid, word + 5, len - 5, sizeof(n->Guid));
        } else if (len == 13 && strncmp(word, "caps:", 5) == 0) {
            unsigned long v = 0;
            size_t k;
            int ok = 1;
            for (k = 5; k < 13; k++) {
                int c = (unsigned char)word[k];
                int d = c >= '0' && c <= '9' ? c - '0' :
                        c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
                if (d < 0) {
                    ok = 0;
                    break;
                }
                v = (v << 4) | (unsigned long)d;
            }
            if (ok) {
                n->Caps = v;
                n->HasCaps = 1;
            }
        }
    }
}

int tr_wcm_parse_tree(TR_WCM *w, const char *text, size_t len, int cut)
{
    /* The node at each depth on the way down, -2 for one left out. */
    int stack[TR_WCM_DEPTH];
    int top = -1;
    const char *p = text;
    const char *end = text + len;
    int read = 0;
    int i;

    tr_wcm_reset(w, 1);
    if (cut) {
        w->Bad++;
    }
    while (p < end) {
        const char *e = p;
        const char *le;
        int depth;
        unsigned long number;
        int state;
        const char *svc;
        const char *id;
        const char *inst;
        const char *rest;
        size_t svcLen;
        size_t idLen;
        size_t instLen;
        int parent;
        TR_WCM_NODE *n;
        while (e < end && *e != '\n') {
            e++;
        }
        le = e;
        if (le > p && le[-1] == '\r') {
            le--;
        }
        if (le == p) {
            p = e < end ? e + 1 : e;
            continue;
        }
        if (e >= end && cut) {
            /* the last line of a cut answer may be cut itself */
            break;
        }
        if (!wcm_line(p, le, &depth, &number, &state, &svc, &svcLen, &id,
                      &idLen, &inst, &instLen, &rest) ||
            depth > top + 1 || depth >= (int)(sizeof(stack) / sizeof(stack[0]))) {
            w->Bad++;
            p = e < end ? e + 1 : e;
            continue;
        }
        top = depth;
        parent = depth == 0 ? 0 : stack[depth - 1];
        if (parent == -2 || state == TR_WCM_ST_GONE) {
            stack[depth] = -2;
            p = e < end ? e + 1 : e;
            continue;
        }
        n = wcm_new(w);
        if (n == NULL) {
            stack[depth] = -2;
            p = e < end ? e + 1 : e;
            continue;
        }
        n->Number = number;
        n->State = state;
        wcm_copy(n->Service, svc, svcLen, sizeof(n->Service));
        wcm_copy(n->DevId, id, idLen, sizeof(n->DevId));
        if (inst != NULL) {
            wcm_copy(n->Inst, inst, instLen, sizeof(n->Inst));
        }
        wcm_fields(n, rest, le);
        stack[depth] = w->Count - 1;
        wcm_link(w, w->Count - 1, parent);
        read++;
        p = e < end ? e + 1 : e;
    }
    for (i = 1; i < w->Count; i++) {
        /* The Tree's instance path: the device id and the host's number,
         * one name per node however many share a device id. */
        char num[16];
        unsigned long v = w->N[i].Number;
        int d = 15;
        num[d] = '\0';
        do {
            num[--d] = (char)('0' + (int)(v % 10UL));
            v /= 10UL;
        } while (v != 0 && d > 0);
        wcm_copy(w->N[i].Id, w->N[i].DevId, strlen(w->N[i].DevId), TR_WCM_ID);
        wcm_cat(w->N[i].Id, "\\WDMHOST&", TR_WCM_ID);
        wcm_cat(w->N[i].Id, num + d, TR_WCM_ID);
        /* parents come before their children */
        wcm_keys(w, i);
    }
    return read;
}

/* ----------------------------------------------------- Windows 95's records */

static unsigned long wcm_get32(const unsigned char *b)
{
    return (unsigned long)b[0] | ((unsigned long)b[1] << 8) |
           ((unsigned long)b[2] << 16) | ((unsigned long)b[3] << 24);
}

/* The location form is a single component with canonical decimal fields. */
int tr_wcm_pci_key_ok(const char *key)
{
    static const unsigned limit[] = { 255, 31, 7 };
    unsigned i;

    if (strlen(key) < 9 || wcm_upper(key[0]) != 'P' ||
        wcm_upper(key[1]) != 'C' || wcm_upper(key[2]) != 'I' ||
        key[3] != '.') {
        return 0;
    }
    key += 4;
    for (i = 0; i < 3; i++) {
        unsigned v = 0;
        if (*key < '0' || *key > '9' ||
            (*key == '0' && key[1] >= '0' && key[1] <= '9')) {
            return 0;
        }
        do {
            v = v * 10 + (unsigned)(*key++ - '0');
            if (v > limit[i]) {
                return 0;
            }
        } while (*key >= '0' && *key <= '9');
        if (*key++ != (i == 2 ? '\0' : '.')) {
            return 0;
        }
    }
    return 1;
}

unsigned long tr_wcm_inventory_size(const unsigned char *data, size_t len)
{
    unsigned long size, head, count, stride, ports, portStride, remain;

    if (data == NULL || len < TR_WCM_INV_PREFIX ||
        wcm_get32(data + 4) != 1) {
        return 0;
    }
    size = wcm_get32(data);
    head = wcm_get32(data + 8);
    count = wcm_get32(data + 12);
    stride = wcm_get32(data + 16);
    ports = wcm_get32(data + 20);
    portStride = wcm_get32(data + 24);
    if (head < TR_WCM_INV_PREFIX || size < head || size > TR_WCM_INV_LIMIT ||
        stride < 44 || count > (size - head) / stride || portStride < 28) {
        return 0;
    }
    remain = size - head - count * stride;
    return ports <= remain / portStride && ports * portStride == remain
           ? size : 0;
}

void tr_wcm_pci_keys(TR_WCM *w, const unsigned char *data, size_t len,
                     TR_WCM_KEY_PROBE probe)
{
    unsigned long size = tr_wcm_inventory_size(data, len);
    int i;

    for (i = 1; i < w->Count; i++) {
        TR_WCM_NODE *n = &w->N[i];
        unsigned long j;
        const unsigned char *r;
        const unsigned char *match = NULL;
        size_t digits = strspn(n->Inst, "0123456789");

        n->PciKey[0] = '\0';
        if (n->Parent != 0 || strncmp(n->DevId, "PCI\\", 4) != 0) {
            continue;
        }
        if (tr_wcm_pci_key_ok(n->Inst)) {
            strcpy(n->PciKey, n->Inst);
            continue;
        }
        /* An old tree's numeric instance can be only its object index.
         * Registry existence alone cannot distinguish the two. */
        if (digits == 0 || n->Inst[digits] != '\0' ||
            size == 0 || size != len || probe == NULL) {
            continue;
        }
        r = data + wcm_get32(data + 8);
        for (j = 0; j < wcm_get32(data + 12); j++, r += wcm_get32(data + 16)) {
            if (wcm_get32(r) == n->Number) {
                if (match != NULL) {
                    match = NULL;
                    break;
                }
                match = r;
            }
        }
        if (match != NULL) {
            unsigned long bus = wcm_get32(match + 4);
            unsigned long dev = wcm_get32(match + 8);
            unsigned long fn = wcm_get32(match + 12);
            unsigned long vid = wcm_get32(match + 16);
            unsigned long pid = wcm_get32(match + 20);
            char id[24], key[24];

            if (bus > 255 || dev > 31 || fn > 7 || vid > 65535 || pid > 65535 ||
                wcm_get32(match + 40) < 2 || wcm_get32(match + 40) > 4) {
                continue;
            }
            sprintf(id, "PCI\\VEN_%04lX&DEV_%04lX", vid, pid);
            if (strncmp(n->DevId, id, strlen(id)) == 0 &&
                (n->DevId[strlen(id)] == '\0' || n->DevId[strlen(id)] == '&')) {
                sprintf(key, "Pci.%lu.%lu.%lu", bus, dev, fn);
                if (probe(key) == 1 && probe(n->Inst) == 0) {
                    strcpy(n->PciKey, key);
                }
            }
        }
    }
    /* Parent key hints are used only for matching interface paths. The
     * Settings adapter exposes just the resolved PCI root key. */
    for (i = 1; i < w->Count; i++) {
        wcm_keys(w, i);
    }
}

/* An id field: ended by a NUL within its bytes, else not read. */
static int wcm_field(char *dst, const unsigned char *src)
{
    size_t n = 0;

    while (n < TR_WCM_ID && src[n] != 0) {
        n++;
    }
    if (n == TR_WCM_ID) {
        return 0;
    }
    memcpy(dst, src, n + 1);
    return 1;
}

int tr_wcm_parse_nodes(TR_WCM *w, const unsigned char *buf, size_t len)
{
    unsigned long count;
    unsigned long i;
    int read = 0;
    int j;

    tr_wcm_reset(w, 0);
    if (len < TR_WK_HDR_BYTES) {
        return -1;
    }
    count = wcm_get32(buf);
    if (count > (len - TR_WK_HDR_BYTES) / TR_WK_NODE_BYTES) {
        return -1;
    }
    for (i = 0; i < count; i++) {
        const unsigned char *r = buf + TR_WK_HDR_BYTES + i * TR_WK_NODE_BYTES;
        unsigned long st = wcm_get32(r);
        TR_WCM_NODE *n;
        n = wcm_new(w);
        if (n == NULL) {
            break;
        }
        if (!wcm_field(n->DevId, r + 8) || !wcm_field(n->ParentId, r + 8 + TR_WCM_ID) ||
            n->DevId[0] == '\0' || st > 3UL) {
            w->Count--;
            w->Bad++;
            continue;
        }
        strcpy(n->Id, n->DevId);
        n->State = st == 1UL ? TR_WCM_ST_STARTED :
                   st == 3UL ? TR_WCM_ST_FAILED : TR_WCM_ST_IDLE;
        n->Removable = (wcm_get32(r + 4) & TR_WK_NODE_REMOVABLE) != 0;
        if ((wcm_get32(r + 4) & TR_WK_NODE_CAPS) != 0) {
            n->Caps = (wcm_get32(r + 4) >> TR_WK_NODE_DEVCAP_SHIFT) &
                      TR_WK_NODE_DEVCAP_MASK;
            n->HasCaps = 1;
        }
        read++;
    }
    /* Parents by id, once every record is in: one not in the list puts its
     * child under the root, and a loop is cut there too. */
    for (j = 1; j < w->Count; j++) {
        int p = 0;
        if (w->N[j].ParentId[0] != '\0') {
            int k = tr_wcm_find(w, w->N[j].ParentId);
            if (k > 0 && k != j) {
                int a = k;
                int guard = 0;
                while (a > 0 && a != j && guard++ < TR_WCM_MAX) {
                    int q = tr_wcm_find(w, w->N[a].ParentId);
                    a = w->N[a].ParentId[0] != '\0' && q > 0 ? q : 0;
                }
                if (a != j) {
                    p = k;
                }
            }
        }
        w->N[j].Parent = p;
    }
    /* Linked in list order. */
    for (j = 1; j < w->Count; j++) {
        int p = w->N[j].Parent;
        w->N[j].Parent = -1;
        wcm_link(w, j, p);
    }
    return read;
}

/* ------------------------------------------------------------ the handles */

int tr_wcm_find(const TR_WCM *w, const char *id)
{
    int i;

    for (i = 0; i < w->Count; i++) {
        if (wcm_eq(w->N[i].Id, id)) {
            return i;
        }
    }
    return -1;
}

void tr_wcm_slots(TR_WCM *w, TR_WCM_SLOTS *s)
{
    int i;
    int k;

    for (k = 0; k < s->Count; k++) {
        s->Node[k] = -1;
    }
    for (i = 0; i < w->Count; i++) {
        for (k = 0; k < s->Count; k++) {
            if (wcm_eq(s->Id[k], w->N[i].Id)) {
                break;
            }
        }
        if (k == s->Count) {
            if (s->Count == TR_WCM_NSLOTS) {
                /* A handle once given is never given to another device:
                 * past the slots, a node gets none and the reading is not
                 * whole. */
                w->N[i].Slot = -1;
                w->Bad++;
                continue;
            }
            wcm_copy(s->Id[k], w->N[i].Id, strlen(w->N[i].Id), TR_WCM_ID);
            s->Count++;
        }
        s->Node[k] = i;
        w->N[i].Slot = k;
    }
}

int tr_wcm_index(const TR_WCM *w, const TR_WCM_SLOTS *s, unsigned long dn)
{
    int i;

    if (dn == 0UL || dn > (unsigned long)s->Count) {
        return -1;
    }
    i = s->Node[dn - 1UL];
    return i >= 0 && i < w->Count ? i : -1;
}

/* ------------------------------------------------------------- the answers */

unsigned long tr_wcm_status(const TR_WCM_NODE *n, unsigned long *problem)
{
    unsigned long st = 0;

    *problem = 0;
    switch (n->State) {
    case TR_WCM_ST_ROOT:
    case TR_WCM_ST_STARTED:
        st = TR_WCM_DN_DRIVER_LOADED | TR_WCM_DN_STARTED;
        break;
    case TR_WCM_ST_FAILED:
        st = TR_WCM_DN_HAS_PROBLEM;
        *problem = TR_WCM_PROB_FAILED_START;
        break;
    case TR_WCM_ST_NODRIVER:
        st = TR_WCM_DN_HAS_PROBLEM;
        *problem = TR_WCM_PROB_FAILED_INSTALL;
        break;
    default:
        break;
    }
    if (n->Removable) {
        st |= TR_WCM_DN_REMOVABLE;
    }
    return st;
}

int tr_wcm_key_is(const TR_WCM *w, int i, const char *key)
{
    char cand[TR_WCM_KEY];
    int k;

    if (i < 0 || i >= w->Count) {
        return 0;
    }
    for (k = 0; tr_wcm_key(w, i, k, cand); k++) {
        if (cand[0] != '\0' && wcm_eq(cand, key)) {
            return 1;
        }
    }
    return 0;
}

int tr_wcm_key_owner(const TR_WCM *w, const char *key)
{
    int i;
    int found = -1;

    for (i = 1; i < w->Count; i++) {
        if (tr_wcm_key_is(w, i, key)) {
            if (found >= 0) {
                return -1;
            }
            found = i;
        }
    }
    return found;
}

size_t tr_wcm_compat(const TR_WCM *w, int i, char *out, size_t cap)
{
    static const char cc[] = "PCI\\CC_0C03";
    const TR_WCM_NODE *n;

    if (i <= 0 || i >= w->Count || !w->Nt || cap < sizeof(cc) + 1) {
        return 0;
    }
    n = &w->N[i];
    /* The older systems' INFs bind these two images to a PCI function only
     * for a USB host controller (design record 0065, section 4). */
    if (strncmp(n->DevId, "PCI\\", 4) != 0 ||
        !(wcm_eq(n->Service, "rdcuxhci") || wcm_eq(n->Service, "rdcuehci"))) {
        return 0;
    }
    memcpy(out, cc, sizeof(cc));
    out[sizeof(cc)] = '\0';
    return sizeof(cc) + 1;
}
