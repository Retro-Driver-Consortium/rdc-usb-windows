/*
 * rdcu_tr_wcmw.c - the USB Tree on Windows NT 3.1 to 4.0 and Windows 95,
 * the half that calls Windows (design record 0065, sections 3 to 5). See
 * rdcu_tr_wcmw.h. The requests are rdc-winwdm's documented ones:
 * \\.\WDMHOST's WH_IOCTL_TREE and WH_IOCTL_REMOVE on NT (its HOSTCTL's),
 * \\.\WDMKIT's WK_GATE_* on Windows 95 (its docs/using/vmm-gateway.md).
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#define RDCU_TR_WCMW_SELF
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdlib.h>
#include <string.h>
#include "rdcu_tr_wcm.h"
#include "rdcu_tr_wcmw.h"

/* rdc-winwdm's control codes: src/qa/hostctl.c (WH_IOCTL_*, device type
 * FILE_DEVICE_UNKNOWN, METHOD_BUFFERED, FILE_ANY_ACCESS, but REMOVE FILE_WRITE_ACCESS) and
 * src/include/wk_gate.h (WK_GATE_*). */
#define WCM_WH_IOCTL_TREE       0x00222410UL    /* function 0x904 */
#define WCM_WH_IOCTL_INVENTORY  0x00226430UL    /* wkhostinv.h, V1 */
#define WCM_WH_IOCTL_REMOVE     0x0022A414UL    /* function 0x905, FILE_WRITE_ACCESS (hcontrol.h) */
#define WCM_WK_GATE_VERSION     0x83372800UL
#define WCM_WK_GATE_OPEN        0x83372804UL
#define WCM_WK_GATE_NODES       0x83372810UL
#define WCM_WK_GATE_REMOVE      0x83372814UL
#define WCM_WK_GATE_NAME_CHARS  320UL

#define WCM_TREE_BYTES          65536UL
#define WCM_STATUS_NO_SUCH_DEVICE 0xC000000EUL

/* The configuration manager's answers (cfgmgr32.h). */
#define WCM_CR_SUCCESS          0x00000000UL
#define WCM_CR_INVALID_POINTER  0x00000003UL
#define WCM_CR_INVALID_DEVNODE  0x00000005UL
#define WCM_CR_NO_SUCH_DEVNODE  0x0000000DUL
#define WCM_CR_FAILURE          0x00000013UL
#define WCM_CR_REMOVE_VETOED    0x00000017UL
#define WCM_CR_BUFFER_SMALL     0x0000001AUL
#define WCM_CR_NO_SUCH_VALUE    0x00000025UL
#define WCM_DRP_HARDWAREID      0x00000002UL
#define WCM_DRP_COMPATIBLEIDS   0x00000003UL
#define WCM_DRP_SERVICE         0x00000005UL
#define WCM_DRP_CLASS           0x00000008UL
#define WCM_DRP_CLASSGUID       0x00000009UL
#define WCM_DRP_DRIVER          0x0000000AUL
#define WCM_DRP_CAPABILITIES    0x00000010UL
#define WCM_PNP_VETO_DEVICE     6UL

static int wcmOn;
static int wcm95;
/* The last reading: 0 whole, 1 read but not whole, 2 not read. */
static int wcmState;
static TR_WCM *wcm;
static TR_WCM_SLOTS *wcmSlots;
static CRITICAL_SECTION wcmLock;

int tr_wcm_setup(int nt, DWORD major, DWORD minor)
{
    if (nt ? major < 5UL : (major == 4UL && minor == 0UL)) {
        wcm = (TR_WCM *)calloc(1, sizeof(TR_WCM));
        wcmSlots = (TR_WCM_SLOTS *)calloc(1, sizeof(TR_WCM_SLOTS));
        if (wcm == NULL || wcmSlots == NULL) {
            free(wcm);
            free(wcmSlots);
            wcm = NULL;
            wcmSlots = NULL;
            return 0;
        }
        InitializeCriticalSection(&wcmLock);
        tr_wcm_reset(wcm, nt);
        tr_wcm_slots(wcm, wcmSlots);
        wcmOn = 1;
        wcm95 = !nt;
    }
    return wcmOn;
}

int tr_wcm_on(void)
{
    return wcmOn;
}

int tr_wcm_on95(void)
{
    return wcm95;
}

/* ------------------------------------------------------------- the doors */

static HANDLE wcm_create(const char *path, DWORD access, DWORD share)
{
    return CreateFileA(path, access, share, NULL, OPEN_EXISTING, 0, NULL);
}

HANDLE tr_door_open(const char *path, DWORD access, DWORD share)
{
    char full[WCM_WK_GATE_NAME_CHARS + 8];
    const char *name;
    HANDLE h;
    HANDLE g;
    DWORD info[4];
    DWORD got = 0;
    unsigned char req[4 + WCM_WK_GATE_NAME_CHARS];
    size_t n;
    DWORD err;

    if (path[0] == '\\') {
        /* \\.\NAME, or an interface's \\?\ path, opened as it is given */
        h = wcm_create(path, access, share);
        name = strncmp(path, "\\\\.\\", 4) == 0 ? path + 4 : NULL;
    } else {
        name = path;
        strcpy(full, "\\\\.\\");
        strncpy(full + 4, path, sizeof(full) - 5);
        full[sizeof(full) - 1] = '\0';
        h = wcm_create(full, access, share);
    }
    if (h != INVALID_HANDLE_VALUE || !wcm95 || name == NULL) {
        return h;
    }
    err = GetLastError();
    n = strlen(name);
    if (n == 0 || n >= WCM_WK_GATE_NAME_CHARS) {
        SetLastError(err);
        return INVALID_HANDLE_VALUE;
    }
    g = wcm_create("\\\\.\\WDMKIT", 0, FILE_SHARE_READ | FILE_SHARE_WRITE);
    if (g == INVALID_HANDLE_VALUE) {
        SetLastError(err);
        return INVALID_HANDLE_VALUE;
    }
    memset(info, 0, sizeof(info));
    if (!tr_door_ioctl(g, WCM_WK_GATE_VERSION, NULL, 0, info, sizeof(info),
                       &got, NULL)) {
        /* a WINWDM.386 without the gateway */
        CloseHandle(g);
        SetLastError(err);
        return INVALID_HANDLE_VALUE;
    }
    memset(req, 0, sizeof(req));
    req[0] = (unsigned char)(access & 0xFFUL);
    req[1] = (unsigned char)((access >> 8) & 0xFFUL);
    req[2] = (unsigned char)((access >> 16) & 0xFFUL);
    req[3] = (unsigned char)((access >> 24) & 0xFFUL);
    memcpy(req + 4, name, n + 1);
    got = 0;
    if (!tr_door_ioctl(g, WCM_WK_GATE_OPEN, req, (DWORD)(4 + n + 1), NULL, 0,
                       &got, NULL)) {
        err = GetLastError();
        CloseHandle(g);
        SetLastError(err);
        return INVALID_HANDLE_VALUE;
    }
    /* Bound: every later control that is not the kit's goes to the
     * device; CloseHandle unbinds it (vxd_gate.c, WK_DIOC_CLOSE). */
    return g;
}

BOOL tr_door_ioctl(HANDLE h, DWORD code, LPVOID in, DWORD inN, LPVOID out,
                   DWORD outN, LPDWORD got, LPOVERLAPPED ov)
{
    if (wcm95) {
        volatile unsigned char *p = (volatile unsigned char *)out;
        DWORD i;
        if (p != NULL) {
            for (i = 0; i < outN; i += 4096UL) {
                p[i] = p[i];
            }
            if (outN != 0) {
                p[outN - 1] = p[outN - 1];
            }
        }
        if (got != NULL) {
            *(volatile DWORD *)got = *(volatile DWORD *)got;
        }
    }
    return DeviceIoControl(h, code, in, inN, out, outN, got, ov);
}

/* ------------------------------------------------------------ the reading */

static int wcm_probe_device_key(const char *key)
{
    static const char devices[] =
        "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Devices\\";
    char path[sizeof(devices) + TR_WCM_ID];
    HKEY h;
    LONG rc;

    strcpy(path, devices);
    strcat(path, key);
    rc = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &h);
    if (rc == ERROR_SUCCESS) {
        RegCloseKey(h);
        return 1;
    }
    return rc == ERROR_FILE_NOT_FOUND || rc == ERROR_PATH_NOT_FOUND ? 0 : -1;
}

static void wcm_read_pci_keys(HANDLE h)
{
    unsigned char head[TR_WCM_INV_PREFIX];
    unsigned char *data = NULL;
    DWORD got = 0;
    DWORD size = 0;
    int i;

    for (i = 1; i < wcm->Count; i++) {
        const TR_WCM_NODE *n = &wcm->N[i];
        if (n->Parent == 0 && strncmp(n->DevId, "PCI\\", 4) == 0 &&
            n->Inst[0] >= '0' && n->Inst[0] <= '9') {
            break;
        }
    }
    if (i < wcm->Count &&
        tr_door_ioctl(h, WCM_WH_IOCTL_INVENTORY, NULL, 0, head, sizeof(head),
                      &got, NULL) && got == sizeof(head)) {
        size = tr_wcm_inventory_size(head, got);
        if (size > sizeof(head)) {
            data = (unsigned char *)malloc(size);
            if (data == NULL ||
                !tr_door_ioctl(h, WCM_WH_IOCTL_INVENTORY, NULL, 0, data, size,
                               &got, NULL) || got != size) {
                size = 0;
            }
        } else {
            size = 0;
        }
    }
    tr_wcm_pci_keys(wcm, data, size, wcm_probe_device_key);
    free(data);
}

/* rdc-winwdm's list read afresh into the shared reading. Under wcmLock. */
static void wcm_read(void)
{
    HANDLE h;
    DWORD got = 0;

    wcmState = 0;

    if (!wcm95) {
        char *text = (char *)malloc(WCM_TREE_BYTES);
        h = wcm_create("\\\\.\\WDMHOST", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE);
        if (text == NULL || h == INVALID_HANDLE_VALUE ||
            !tr_door_ioctl(h, WCM_WH_IOCTL_TREE, NULL, 0, text, WCM_TREE_BYTES,
                           &got, NULL) || got > WCM_TREE_BYTES) {
            tr_wcm_reset(wcm, 1);
            /* the host not there, or not answering */
            wcmState = 2;
        } else {
            tr_wcm_parse_tree(wcm, text, (size_t)got, got == WCM_TREE_BYTES);
            wcm_read_pci_keys(h);
        }
        if (h != INVALID_HANDLE_VALUE) {
            CloseHandle(h);
        }
        free(text);
    } else {
        unsigned char *buf = NULL;
        DWORD cap = 65536UL;
        int tries;
        int done = 0;
        h = wcm_create("\\\\.\\WDMKIT", 0, FILE_SHARE_READ | FILE_SHARE_WRITE);
        for (tries = 0; tries < 3 && h != INVALID_HANDLE_VALUE && !done; tries++) {
            free(buf);
            buf = (unsigned char *)calloc(1, cap);
            if (buf == NULL) {
                break;
            }
            got = 0;
            if (tr_door_ioctl(h, WCM_WK_GATE_NODES, NULL, 0, buf, cap, &got,
                              NULL)) {
                done = tr_wcm_parse_nodes(wcm, buf, (size_t)got) >= 0;
                break;
            }
            if (GetLastError() != ERROR_MORE_DATA) {
                break;
            }
            {
                DWORD need = (DWORD)buf[4] | ((DWORD)buf[5] << 8) |
                             ((DWORD)buf[6] << 16) | ((DWORD)buf[7] << 24);
                if (need <= cap || need > 0x40000UL) {
                    break;
                }
                cap = need;
            }
        }
        if (!done) {
            tr_wcm_reset(wcm, 0);
            wcmState = 2;
        }
        free(buf);
        if (h != INVALID_HANDLE_VALUE) {
            CloseHandle(h);
        }
    }
    tr_wcm_slots(wcm, wcmSlots);
    if (wcmState == 0 && wcm->Bad != 0) {
        wcmState = 1;
    }
}

int tr_wcm_whole(void)
{
    return !wcmOn || wcmState == 0;
}

static int wcm_index(DWORD dn)
{
    return tr_wcm_index(wcm, wcmSlots, (unsigned long)dn);
}

static DWORD wcm_handle(int i)
{
    return (DWORD)wcm->N[i].Slot + 1UL;
}

/* ------------------------------------------------------------ the answers */

DWORD WINAPI tr_wcm_locate(DWORD *dn, char *id, ULONG flags)
{
    int i;
    DWORD cr;

    (void)flags;
    if (!wcmOn || dn == NULL) {
        return WCM_CR_INVALID_POINTER;
    }
    EnterCriticalSection(&wcmLock);
    if (id == NULL || id[0] == '\0') {
        /* The root: each walk starts here, so the list is read again; a
         * list not read is the configuration manager not answering. */
        wcm_read();
        i = wcmState == 2 ? -2 : 0;
    } else {
        i = tr_wcm_find(wcm, id);
    }
    if (i == -2) {
        cr = WCM_CR_FAILURE;
    } else if (i < 0 || wcm->N[i].Slot < 0) {
        cr = WCM_CR_NO_SUCH_DEVNODE;
    } else {
        *dn = wcm_handle(i);
        cr = WCM_CR_SUCCESS;
    }
    LeaveCriticalSection(&wcmLock);
    return cr;
}

static DWORD wcm_rel(DWORD *out, DWORD dn, int which)
{
    int i;
    int j;
    DWORD cr = WCM_CR_NO_SUCH_DEVNODE;

    if (!wcmOn || out == NULL) {
        return WCM_CR_INVALID_POINTER;
    }
    EnterCriticalSection(&wcmLock);
    i = wcm_index(dn);
    if (i < 0) {
        cr = WCM_CR_INVALID_DEVNODE;
    } else {
        j = which == 0 ? wcm->N[i].Child :
            which == 1 ? wcm->N[i].Sibling : wcm->N[i].Parent;
        if (j >= 0 && wcm->N[j].Slot < 0) {
            /* a node given no handle: the reading is not whole */
            cr = WCM_CR_FAILURE;
        } else if (j >= 0) {
            *out = wcm_handle(j);
            cr = WCM_CR_SUCCESS;
        }
    }
    LeaveCriticalSection(&wcmLock);
    return cr;
}

DWORD WINAPI tr_wcm_child(DWORD *out, DWORD dn, ULONG flags)
{
    (void)flags;
    return wcm_rel(out, dn, 0);
}

DWORD WINAPI tr_wcm_sibling(DWORD *out, DWORD dn, ULONG flags)
{
    (void)flags;
    return wcm_rel(out, dn, 1);
}

DWORD WINAPI tr_wcm_parent(DWORD *out, DWORD dn, ULONG flags)
{
    (void)flags;
    return wcm_rel(out, dn, 2);
}

DWORD WINAPI tr_wcm_device_id(DWORD dn, char *buf, ULONG len, ULONG flags)
{
    int i;
    DWORD cr = WCM_CR_SUCCESS;

    (void)flags;
    if (!wcmOn || buf == NULL) {
        return WCM_CR_INVALID_POINTER;
    }
    EnterCriticalSection(&wcmLock);
    i = wcm_index(dn);
    if (i < 0) {
        cr = WCM_CR_INVALID_DEVNODE;
    } else if (strlen(wcm->N[i].Id) + 1 > len) {
        cr = WCM_CR_BUFFER_SMALL;
    } else {
        strcpy(buf, wcm->N[i].Id);
    }
    LeaveCriticalSection(&wcmLock);
    return cr;
}

DWORD WINAPI tr_wcm_status_of(ULONG *status, ULONG *problem, DWORD dn,
                              ULONG flags)
{
    int i;
    DWORD cr = WCM_CR_SUCCESS;
    unsigned long pr;

    (void)flags;
    if (!wcmOn || status == NULL || problem == NULL) {
        return WCM_CR_INVALID_POINTER;
    }
    EnterCriticalSection(&wcmLock);
    i = wcm_index(dn);
    if (i < 0) {
        cr = WCM_CR_INVALID_DEVNODE;
    } else {
        *status = (ULONG)tr_wcm_status(&wcm->N[i], &pr);
        *problem = (ULONG)pr;
    }
    LeaveCriticalSection(&wcmLock);
    return cr;
}

/* A text into the caller's buffer, as the configuration manager answers:
 * *len in is the room, out the bytes the value needs. */
static DWORD wcm_give(const char *data, ULONG n, ULONG kind, ULONG *type,
                      void *buf, ULONG *len)
{
    ULONG room = *len;

    if (type != NULL) {
        *type = kind;
    }
    *len = n;
    if (buf == NULL || room < n) {
        return WCM_CR_BUFFER_SMALL;
    }
    memcpy(buf, data, n);
    return WCM_CR_SUCCESS;
}

DWORD WINAPI tr_wcm_property(DWORD dn, ULONG prop, ULONG *type, void *buf,
                             ULONG *len, ULONG flags)
{
    int i;
    DWORD cr = WCM_CR_NO_SUCH_VALUE;
    char msz[TR_WCM_ID + 2];
    size_t n;

    (void)flags;
    if (!wcmOn || len == NULL) {
        return WCM_CR_INVALID_POINTER;
    }
    EnterCriticalSection(&wcmLock);
    i = wcm_index(dn);
    if (i < 0) {
        cr = WCM_CR_INVALID_DEVNODE;
    } else if (wcm95 || i == 0) {
        /* Windows 95: every value is the registry's (prop9x); the root has
         * none of its own. */
        cr = WCM_CR_NO_SUCH_VALUE;
    } else if (prop == WCM_DRP_HARDWAREID) {
        n = strlen(wcm->N[i].DevId);
        memcpy(msz, wcm->N[i].DevId, n + 1);
        msz[n + 1] = '\0';
        cr = wcm_give(msz, (ULONG)(n + 2), REG_MULTI_SZ, type, buf, len);
    } else if (prop == WCM_DRP_COMPATIBLEIDS) {
        n = tr_wcm_compat(wcm, i, msz, sizeof(msz));
        if (n != 0) {
            cr = wcm_give(msz, (ULONG)n, REG_MULTI_SZ, type, buf, len);
        }
    } else if (prop == WCM_DRP_DRIVER && wcm->N[i].PciKey[0] != '\0') {
        const char *key = wcm->N[i].PciKey;
        cr = wcm_give(key, (ULONG)strlen(key) + 1, REG_SZ, type, buf, len);
    } else if (prop == WCM_DRP_SERVICE && wcm->N[i].Service[0] != '\0') {
        cr = wcm_give(wcm->N[i].Service, (ULONG)strlen(wcm->N[i].Service) + 1,
                      REG_SZ, type, buf, len);
    } else if (prop == WCM_DRP_CLASS && wcm->N[i].Class[0] != '\0') {
        /* rdc-winwdm's class: field (its design record 0034) */
        cr = wcm_give(wcm->N[i].Class, (ULONG)strlen(wcm->N[i].Class) + 1,
                      REG_SZ, type, buf, len);
    } else if (prop == WCM_DRP_CLASSGUID && wcm->N[i].Guid[0] != '\0') {
        cr = wcm_give(wcm->N[i].Guid, (ULONG)strlen(wcm->N[i].Guid) + 1,
                      REG_SZ, type, buf, len);
    } else if (prop == WCM_DRP_CAPABILITIES && wcm->N[i].HasCaps) {
        DWORD caps = (DWORD)wcm->N[i].Caps;
        cr = wcm_give((const char *)&caps, sizeof(caps), REG_DWORD, type, buf,
                      len);
    }
    LeaveCriticalSection(&wcmLock);
    return cr;
}

/* The removal relations: none. The host's removal takes a node's subtree
 * and nothing else (hbus.c, WhNodeRemove); Windows 95's as Device
 * Manager's. */
DWORD WINAPI tr_wcm_list_size(PULONG len, PCSTR id, ULONG flags)
{
    (void)id;
    (void)flags;
    if (len != NULL) {
        *len = 0;
    }
    return WCM_CR_NO_SUCH_VALUE;
}

DWORD WINAPI tr_wcm_list(PCSTR id, PCHAR buf, ULONG len, ULONG flags)
{
    (void)id;
    (void)flags;
    if (buf != NULL && len >= 2) {
        buf[0] = '\0';
        buf[1] = '\0';
    }
    return WCM_CR_NO_SUCH_VALUE;
}

/* The query is the first half of the one request, so it is answered at
 * the removal (record 0065, section 5). */
DWORD WINAPI tr_wcm_query_remove(DWORD dn, ULONG flags)
{
    int i;

    (void)flags;
    if (!wcmOn) {
        return WCM_CR_INVALID_POINTER;
    }
    EnterCriticalSection(&wcmLock);
    i = wcm_index(dn);
    LeaveCriticalSection(&wcmLock);
    return i < 0 ? WCM_CR_INVALID_DEVNODE : WCM_CR_SUCCESS;
}

DWORD WINAPI tr_wcm_remove(DWORD dn, ULONG flags)
{
    int i;
    HANDLE h;
    DWORD got = 0;
    DWORD cr;
    unsigned long number = 0;
    char id[TR_WCM_ID];

    (void)flags;
    if (!wcmOn) {
        return WCM_CR_INVALID_POINTER;
    }
    EnterCriticalSection(&wcmLock);
    i = wcm_index(dn);
    if (i > 0) {
        number = wcm->N[i].Number;
        strcpy(id, wcm->N[i].Id);
    }
    LeaveCriticalSection(&wcmLock);
    if (i <= 0) {
        return WCM_CR_INVALID_DEVNODE;
    }
    if (!wcm95) {
        DWORD io[1];
        /* WH_IOCTL_REMOVE is FILE_WRITE_ACCESS: the host is opened for writing; an account
         * that may not write to it gets CR_ACCESS_DENIED (tr_wcm_open_cr) */
        h = wcm_create("\\\\.\\WDMHOST", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE);
        if (h == INVALID_HANDLE_VALUE) {
            return tr_wcm_open_cr(GetLastError());
        }
        io[0] = (DWORD)number;
        if (!tr_door_ioctl(h, WCM_WH_IOCTL_REMOVE, io, sizeof(io), io,
                           sizeof(io), &got, NULL) || got < sizeof(io)) {
            cr = WCM_CR_FAILURE;
        } else if (io[0] == 0UL) {
            cr = WCM_CR_SUCCESS;
        } else if (io[0] == WCM_STATUS_NO_SUCH_DEVICE) {
            cr = WCM_CR_NO_SUCH_DEVNODE;
        } else if ((io[0] & 0xC0000000UL) == 0xC0000000UL) {
            /* a node of the subtree refused, or its removal failed */
            cr = WCM_CR_REMOVE_VETOED;
        } else {
            cr = WCM_CR_SUCCESS;
        }
        CloseHandle(h);
        return cr;
    }
    h = wcm_create("\\\\.\\WDMKIT", 0, FILE_SHARE_READ | FILE_SHARE_WRITE);
    if (h == INVALID_HANDLE_VALUE) {
        return WCM_CR_FAILURE;
    }
    {
        DWORD answer = 0xFFFFFFFFUL;
        if (tr_door_ioctl(h, WCM_WK_GATE_REMOVE, id, (DWORD)strlen(id) + 1,
                          &answer, sizeof(answer), &got, NULL)) {
            cr = got >= sizeof(answer) ? answer : WCM_CR_SUCCESS;
        } else {
            DWORD e = GetLastError();
            cr = e == ERROR_ACCESS_DENIED ? WCM_CR_REMOVE_VETOED :
                 e == ERROR_FILE_NOT_FOUND ? WCM_CR_NO_SUCH_DEVNODE :
                 WCM_CR_FAILURE;
        }
    }
    CloseHandle(h);
    return cr;
}

DWORD WINAPI tr_wcm_eject(DWORD dn, PULONG veto, LPSTR name, ULONG len,
                          ULONG flags)
{
    DWORD cr = tr_wcm_remove(dn, flags);

    if (veto != NULL) {
        *veto = cr == WCM_CR_REMOVE_VETOED ? WCM_PNP_VETO_DEVICE : 0UL;
    }
    if (name != NULL && len != 0) {
        name[0] = '\0';
    }
    return cr;
}

DWORD WINAPI tr_wcm_query_and_remove(DWORD dn, PULONG veto, LPWSTR name,
                                     ULONG len, ULONG flags)
{
    DWORD cr = tr_wcm_remove(dn, flags);

    if (veto != NULL) {
        *veto = cr == WCM_CR_REMOVE_VETOED ? WCM_PNP_VETO_DEVICE : 0UL;
    }
    if (name != NULL && len != 0) {
        name[0] = 0;
    }
    return cr;
}

int tr_wcm_driver_owner(const char *key, DWORD *dn)
{
    int i;

    if (!wcmOn || wcm95) {
        return -1;
    }
    EnterCriticalSection(&wcmLock);
    i = tr_wcm_key_owner(wcm, key);
    if (i > 0 && wcm->N[i].Slot >= 0) {
        *dn = wcm_handle(i);
    } else {
        i = 0;
    }
    LeaveCriticalSection(&wcmLock);
    return i > 0 ? 1 : 0;
}

/* ------------------------------------------------ names bound at run time */

/* A routine of a module the program has loaded, by name; NULL where the
 * module or the name is missing (NT 3.5 and NT 3.1, record 0065, section
 * 2). shell32.dll stays in the import table by ShellExecuteA, which every
 * system exports. */
static FARPROC wcm_proc(const char *module, const char *name)
{
    HMODULE m = GetModuleHandleA(module);

    return m != NULL ? GetProcAddress(m, name) : NULL;
}

typedef BOOL (WINAPI *PFN_W_NOTIFY)(DWORD, PNOTIFYICONDATAA);
typedef BOOL (WINAPI *PFN_W_EXECEX)(SHELLEXECUTEINFOA *);
typedef LPITEMIDLIST (WINAPI *PFN_W_BROWSE)(LPBROWSEINFOA);
typedef BOOL (WINAPI *PFN_W_PATH)(LPCITEMIDLIST, LPSTR);
typedef HRESULT (WINAPI *PFN_W_MALLOC)(LPMALLOC *);
typedef int (WINAPI *PFN_W_RGN)(HWND, HRGN, BOOL);
typedef BOOL (WINAPI *PFN_W_FRAME)(HDC, LPRECT, UINT, UINT);
typedef BOOL (WINAPI *PFN_W_ICONEX)(HDC, int, int, HICON, int, int, UINT,
                                    HBRUSH, UINT);
typedef HWND (WINAPI *PFN_W_FINDEX)(HWND, HWND, LPCSTR, LPCSTR);
typedef HANDLE (WINAPI *PFN_W_IMAGE)(HINSTANCE, LPCSTR, UINT, int, int, UINT);
typedef BOOL (WINAPI *PFN_W_DEFITEM)(HMENU, UINT, UINT);
typedef DWORD (WINAPI *PFN_W_SHORT)(LPCSTR, LPSTR, DWORD);
typedef BOOL (WINAPI *PFN_W_VERSION)(LPOSVERSIONINFOA);
typedef int (WINAPI *PFN_W_LCMAP)(LCID, DWORD, LPCSTR, int, LPSTR, int);

/* No notification area to put an icon in. */
BOOL tr_shell_notify_icon(DWORD msg, PNOTIFYICONDATAA data)
{
    PFN_W_NOTIFY f = (PFN_W_NOTIFY)wcm_proc("shell32.dll", "Shell_NotifyIconA");

    return f != NULL ? f(msg, data) : FALSE;
}

/* ShellExecuteA in its place: no process handle is given back. */
BOOL tr_shell_execute_ex(SHELLEXECUTEINFOA *info)
{
    PFN_W_EXECEX f = (PFN_W_EXECEX)wcm_proc("shell32.dll", "ShellExecuteExA");
    HINSTANCE r;

    if (f != NULL) {
        return f(info);
    }
    r = ShellExecuteA(info->hwnd, info->lpVerb, info->lpFile,
                      info->lpParameters, info->lpDirectory, info->nShow);
    info->hInstApp = r;
    info->hProcess = NULL;
    return (unsigned long)(size_t)r > 32UL;
}

/* No folder dialog: answered as cancelled. */
#ifdef RDCU_TREE_EARLY
int tr_shell_has_folder_picker(void)
{
    return wcm_proc("shell32.dll", "SHBrowseForFolderA") != NULL &&
           wcm_proc("shell32.dll", "SHGetPathFromIDListA") != NULL &&
           wcm_proc("shell32.dll", "SHGetMalloc") != NULL;
}
#endif

LPITEMIDLIST tr_sh_browse_for_folder(LPBROWSEINFOA info)
{
    PFN_W_BROWSE f = (PFN_W_BROWSE)wcm_proc("shell32.dll", "SHBrowseForFolderA");

    return f != NULL ? f(info) : NULL;
}

BOOL tr_sh_get_path(LPCITEMIDLIST list, LPSTR path)
{
    PFN_W_PATH f = (PFN_W_PATH)wcm_proc("shell32.dll", "SHGetPathFromIDListA");

    return f != NULL ? f(list, path) : FALSE;
}

HRESULT tr_sh_get_malloc(LPMALLOC *out)
{
    PFN_W_MALLOC f = (PFN_W_MALLOC)wcm_proc("shell32.dll", "SHGetMalloc");

    if (f != NULL) {
        return f(out);
    }
    *out = NULL;
    return E_NOTIMPL;
}

/* The pop-up stays square; its caller keeps the region it gave. */
int tr_set_window_rgn(HWND wnd, HRGN rgn, BOOL redraw)
{
    PFN_W_RGN f = (PFN_W_RGN)wcm_proc("user32.dll", "SetWindowRgn");

    return f != NULL ? f(wnd, rgn, redraw) : 0;
}

/* The caption button's frame left undrawn. */
BOOL tr_draw_frame_control(HDC dc, LPRECT rc, UINT type, UINT state)
{
    PFN_W_FRAME f = (PFN_W_FRAME)wcm_proc("user32.dll", "DrawFrameControl");

    return f != NULL ? f(dc, rc, type, state) : FALSE;
}

/* DrawIcon at the icon's own size in its place. */
BOOL tr_draw_icon_ex(HDC dc, int x, int y, HICON icon, int cx, int cy,
                     UINT step, HBRUSH brush, UINT flags)
{
    PFN_W_ICONEX f = (PFN_W_ICONEX)wcm_proc("user32.dll", "DrawIconEx");

    if (f != NULL) {
        return f(dc, x, y, icon, cx, cy, step, brush, flags);
    }
    return DrawIcon(dc, x, y, icon);
}

/* No taskbar to find a window in. */
HWND tr_find_window_ex(HWND parent, HWND after, LPCSTR cls, LPCSTR title)
{
    PFN_W_FINDEX f = (PFN_W_FINDEX)wcm_proc("user32.dll", "FindWindowExA");

    return f != NULL ? f(parent, after, cls, title) : NULL;
}

/* An icon resource by LoadIconA at the system's icon size; nothing else. */
HANDLE tr_load_image(HINSTANCE inst, LPCSTR name, UINT type, int cx, int cy,
                     UINT flags)
{
    PFN_W_IMAGE f = (PFN_W_IMAGE)wcm_proc("user32.dll", "LoadImageA");

    if (f != NULL) {
        return f(inst, name, type, cx, cy, flags);
    }
    return type == IMAGE_ICON ? (HANDLE)LoadIconA(inst, name) : NULL;
}

BOOL tr_set_menu_default_item(HMENU menu, UINT item, UINT byPos)
{
    PFN_W_DEFITEM f = (PFN_W_DEFITEM)wcm_proc("user32.dll", "SetMenuDefaultItem");

    return f != NULL ? f(menu, item, byPos) : FALSE;
}

/* The path as given, where no short form can be asked for. */
DWORD tr_get_short_path_name(LPCSTR path, LPSTR out, DWORD cap)
{
    PFN_W_SHORT f = (PFN_W_SHORT)wcm_proc("kernel32.dll", "GetShortPathNameA");
    DWORD n;

    if (f != NULL) {
        return f(path, out, cap);
    }
    n = (DWORD)strlen(path);
    if (n + 1 > cap) {
        return n + 1;
    }
    memmove(out, path, n + 1);
    return n;
}

/* GetVersion's answer where GetVersionExA is missing: the version and, on
 * NT, the build; no service pack. */
BOOL tr_get_version_ex(LPOSVERSIONINFOA info)
{
    PFN_W_VERSION f = (PFN_W_VERSION)wcm_proc("kernel32.dll", "GetVersionExA");
    DWORD v;
    DWORD size;

    if (f != NULL) {
        return f(info);
    }
    size = info->dwOSVersionInfoSize;
    if (size < sizeof(OSVERSIONINFOA)) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    memset(info, 0, size);
    info->dwOSVersionInfoSize = size;
    v = GetVersion();
    info->dwMajorVersion = v & 0xFFUL;
    info->dwMinorVersion = (v >> 8) & 0xFFUL;
    if ((v & 0x80000000UL) == 0) {
        info->dwPlatformId = VER_PLATFORM_WIN32_NT;
        info->dwBuildNumber = (v >> 16) & 0x7FFFUL;
    } else {
        info->dwPlatformId = info->dwMajorVersion >= 4UL ?
                             VER_PLATFORM_WIN32_WINDOWS : VER_PLATFORM_WIN32s;
    }
    return TRUE;
}

/* The ASCII range alone where LCMapStringA is missing: its upper and
 * lower case maps, every other byte as it is. */
int tr_lcmap_string(LCID lcid, DWORD flags, LPCSTR src, int n, LPSTR dst,
                    int cap)
{
    PFN_W_LCMAP f = (PFN_W_LCMAP)wcm_proc("kernel32.dll", "LCMapStringA");
    int i;

    if (f != NULL) {
        return f(lcid, flags, src, n, dst, cap);
    }
    if (n < 0) {
        n = (int)strlen(src) + 1;
    }
    if (cap == 0) {
        return n;
    }
    if (n > cap) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return 0;
    }
    for (i = 0; i < n; i++) {
        char c = src[i];
        if ((flags & LCMAP_UPPERCASE) != 0 && c >= 'a' && c <= 'z') {
            c = (char)(c - 32);
        } else if ((flags & LCMAP_LOWERCASE) != 0 && c >= 'A' && c <= 'Z') {
            c = (char)(c + 32);
        }
        dst[i] = c;
    }
    return n;
}
