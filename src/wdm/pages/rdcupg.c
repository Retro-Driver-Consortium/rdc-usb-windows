/*
 * Windows 95 Device Manager pages, design record 0095.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <windows.h>
#include <setupx.h>
#include <prsht.h>
#include <string.h>
#include "rdcupg.h"
#define RDCU_PERF_BANDWIDTH_ONLY
#include "rdcu_perf.h"

typedef BOOL (FAR PASCAL *PAGE_DIALOG)(HWND, UINT, WPARAM, LPARAM);
typedef char page_size_is_38[sizeof(PROPSHEETPAGE) == 38 ? 1 : -1];

#define NAME_CHARS 320

typedef struct {
    HGLOBAL memory;
    HKEY key;
    UINT level;
    char link[NAME_CHARS];
} PAGE_DATA;

static HINSTANCE instance;
static const char log_value[] = "RdcUsbLogVerbosity";

int FAR PASCAL LibMain(HINSTANCE module, WORD data, WORD heap, LPSTR cmd)
{
    (void)data;
    (void)cmd;
    instance = module;
    if (heap)
        UnlockData(0);
    return 1;
}

int FAR PASCAL WEP(int reason)
{
    (void)reason;
    return 1;
}

static void free_page(PAGE_DATA FAR *data)
{
    HGLOBAL memory = data->memory;

    if (data->key)
        SURegCloseKey(data->key);
    GlobalUnlock(memory);
    GlobalFree(memory);
}

static UINT FAR PASCAL __loadds page_notify(HWND hwnd, UINT message,
                                             LPPROPSHEETPAGE page)
{
    (void)hwnd;
    if (message == PSPCB_RELEASE)
        free_page((PAGE_DATA FAR *)page->lParam);
    return 1;
}

static void show_bandwidth(HWND hwnd, LPCSTR link);

static BOOL FAR PASCAL __loadds advanced_dialog(HWND hwnd, UINT message,
                                                  WPARAM wp, LPARAM lp)
{
    PAGE_DATA FAR *data = (PAGE_DATA FAR *)GetWindowLong(hwnd, DWL_USER);
    DWORD level;
    DWORD type;
    DWORD bytes;

    if (message == WM_INITDIALOG) {
        data = (PAGE_DATA FAR *)((LPPROPSHEETPAGE)lp)->lParam;
        SetWindowLong(hwnd, DWL_USER, (LONG)data);
        show_bandwidth(hwnd, data->link);
        bytes = sizeof(level);
        if (SURegQueryValueEx(data->key, log_value, NULL, &type,
                              (LPSTR)&level, &bytes) == 0 &&
            bytes == sizeof(level) && (type == REG_BINARY || type == REG_DWORD) &&
            level <= 2) {
            data->level = (UINT)level;
            CheckRadioButton(hwnd, ID_LOG_OFF, ID_LOG_FULL, ID_LOG_OFF + data->level);
        } else {
            data->level = 3;
            EnableWindow(GetDlgItem(hwnd, ID_LOG_OFF), FALSE);
            EnableWindow(GetDlgItem(hwnd, ID_LOG_ON), FALSE);
            EnableWindow(GetDlgItem(hwnd, ID_LOG_FULL), FALSE);
            SetDlgItemText(hwnd, ID_STATUS, "The driver's logging level is unavailable.");
        }
        return TRUE;
    }
    if (!data || data->level > 2)
        return FALSE;
    if (message == WM_COMMAND && wp >= ID_LOG_OFF && wp <= ID_LOG_FULL &&
        HIWORD(lp) == BN_CLICKED) {
        SendMessage(GetParent(hwnd), wp == ID_LOG_OFF + data->level ?
                    PSM_UNCHANGED : PSM_CHANGED, hwnd, 0L);
        return TRUE;
    }
    if (message == WM_NOTIFY &&
        ((NMHDR FAR *)lp)->code == PSN_APPLY) {
        for (level = 0; level <= 2; ++level) {
            if (IsDlgButtonChecked(hwnd, ID_LOG_OFF + (UINT)level))
                break;
        }
        if (level <= 2 && level != data->level) {
            if (SURegSetValueEx(data->key, log_value, 0, REG_BINARY,
                                (LPBYTE)&level, sizeof(level)) != 0) {
                SetDlgItemText(hwnd, ID_STATUS, "Could not save the logging level.");
                SetWindowLong(hwnd, DWL_MSGRESULT, PSNRET_INVALID_NOCHANGEPAGE);
                return TRUE;
            }
            data->level = (UINT)level;
            SetDlgItemText(hwnd, ID_STATUS, "Restart the controller or Windows to apply the new level.");
        }
        SetWindowLong(hwnd, DWL_MSGRESULT, 0);
        return TRUE;
    }
    return FALSE;
}

/* The thunk calls take flat addresses. The temporary buffers are on the
 * task stack for the entire synchronous call. See record 0095. */
typedef DWORD (FAR PASCAL *LOAD_32)(LPCSTR, DWORD, DWORD);
typedef DWORD (FAR PASCAL *FIND_32)(DWORD, LPCSTR);
typedef DWORD (FAR PASCAL *FREE_32)(DWORD);
typedef DWORD (FAR PASCAL *FLAT_32)(LPVOID, UINT);
typedef DWORD (__cdecl FAR *CALL_32)(DWORD, DWORD, DWORD, ...);
typedef struct {
    DWORD module;
    FREE_32 unload;
    CALL_32 call;
    FLAT_32 flat;
    DWORD create, control, close;
} HUB_IO;

#define INVALID_32_HANDLE 0xffffffffUL
#define OPEN_EXISTING_32 3UL
#define WK_GATE_VERSION 0x83372800UL
#define WK_GATE_OPEN    0x83372804UL
#define ROOT_HUB_NAME   0x00220408UL
#define HUB_CHILD_NAME  0x00220414UL
#define HUB_NODE_INFO   0x00220408UL
#define HUB_CONNECTION  0x00220448UL
#define HUB_DESCRIPTOR  0x00220410UL
#define NODE_BYTES      76
#define CONN_BYTES      35
#define PIPE_BYTES      11
#define MAX_PIPES       32
#define MAX_HUB_TIERS   6

static BOOL hub_io_start(HUB_IO *io)
{
    HMODULE kernel = GetModuleHandle("KERNEL");
    LOAD_32 load = (LOAD_32)GetProcAddress(kernel, "LOADLIBRARYEX32W");
    FIND_32 find = (FIND_32)GetProcAddress(kernel, "GETPROCADDRESS32W");

    io->unload = (FREE_32)GetProcAddress(kernel, "FREELIBRARY32W");
    io->call = (CALL_32)GetProcAddress(kernel, "_CALLPROCEX32W");
    io->flat = (FLAT_32)GetProcAddress(kernel, "GETVDMPOINTER32W");
    io->module = 0;
    if (!load || !find || !io->unload || !io->call || !io->flat)
        return FALSE;
    io->module = load("KERNEL32.DLL", 0, 0);
    if (!io->module)
        return FALSE;
    io->create = find(io->module, "CreateFileA");
    io->control = find(io->module, "DeviceIoControl");
    io->close = find(io->module, "CloseHandle");
    return io->create && io->control && io->close;
}

static DWORD hub_control(const HUB_IO *io, DWORD handle, DWORD code,
                         const void FAR *in, DWORD in_size,
                         void FAR *out, DWORD out_size)
{
    DWORD returned = 0;
    DWORD input = in ? io->flat((LPVOID)in, 1) : 0;
    DWORD output = out ? io->flat(out, 1) : 0;
    DWORD count = io->flat(&returned, 1);
    volatile BYTE FAR *resident = (volatile BYTE FAR *)out;

    if ((in && !input) || (out && !output) || !count)
        return 0;
    if (out) {
        /* The gateway checks that the output's pages are writable. */
        resident[0] = resident[0];
        resident[out_size - 1] = resident[out_size - 1];
    }
    if (!io->call(8UL, 0UL, io->control, handle, code, input, in_size,
                  output, out_size, count, 0UL))
        return 0;
    return returned;
}

static DWORD hub_open(const HUB_IO *io, LPCSTR link)
{
    const char prefix[] = "\\DosDevices\\";
    char gateway[] = "\\\\.\\WDMKIT";
    BYTE request[4 + NAME_CHARS];
    DWORD version[4] = {0};
    DWORD handle;
    DWORD path = io->flat(gateway, 1);
    DWORD in = io->flat(request, 1);
    DWORD count = io->flat(version, 1);

    if (!path || !in || !count)
        return INVALID_32_HANDLE;
    if (_fstrnicmp(link, prefix, sizeof(prefix) - 1) == 0)
        link += sizeof(prefix) - 1;
    if (!*link || _fstrlen(link) >= NAME_CHARS)
        return INVALID_32_HANDLE;
    handle = io->call(7UL, 0UL, io->create, path,
                      0UL, 3UL, 0UL, OPEN_EXISTING_32, 0UL, 0UL);
    if (handle == INVALID_32_HANDLE)
        return handle;
    memset(request, 0, sizeof(request));
    _fstrcpy((LPSTR)(request + 4), link);
    if (!hub_control(io, handle, WK_GATE_VERSION, NULL, 0, version, sizeof(version)) ||
        !io->call(8UL, 0UL, io->control, handle, WK_GATE_OPEN,
                  in, 5UL + _fstrlen(link), 0UL, 0UL, count, 0UL)) {
        io->call(1UL, 0UL, io->close, handle);
        return INVALID_32_HANDLE;
    }
    return handle;
}

/* Record 0020 and the Tree's rdcu_tr_core.h: packed connection/descriptor
 * answers. The active configuration value is distinct from its index. */
static int port_current(const HUB_IO *io, DWORD handle, DWORD port,
                        BYTE config, BYTE configs, BYTE speed)
{
    BYTE req[12 + 9];
    unsigned int i;

    for (i = 0; i < configs; ++i) {
        memset(req, 0, sizeof(req));
        req[0] = (BYTE)port;
        req[4] = 0x80;           /* device-to-host, standard, device */
        req[5] = 6;              /* GET_DESCRIPTOR */
        req[6] = (BYTE)i;
        req[7] = 2;              /* configuration descriptor */
        req[10] = 9;
        if (hub_control(io, handle, HUB_DESCRIPTOR, req, sizeof(req),
                        req, sizeof(req)) == sizeof(req) &&
            req[12] >= 9 && req[13] == 2 && req[17] == config)
            return req[20] * (speed >= 3 ? 8 : 2);
    }
    return -1;
}

static unsigned int hub_port_count(const HUB_IO *io, DWORD handle, BYTE *hub)
{
    DWORD node_type = 0;

    memset(hub, 0, NODE_BYTES);
    if (hub_control(io, handle, HUB_NODE_INFO, &node_type, sizeof(node_type),
                    hub, NODE_BYTES) < NODE_BYTES)
        return 0;
    return hub[6];
}

static DWORD hub_connection(const HUB_IO *io, DWORD handle, DWORD port, BYTE *conn)
{
    return hub_control(io, handle, HUB_CONNECTION, &port, sizeof(port),
                       conn, CONN_BYTES + MAX_PIPES * PIPE_BYTES);
}

typedef struct {
    BYTE name[8 + 2 * NAME_CHARS];
    BYTE conn[CONN_BYTES + MAX_PIPES * PIPE_BYTES];
    char link[NAME_CHARS];
    char path[4 * MAX_HUB_TIERS + 1];
    unsigned int rows;
} BANDWIDTH_WALK;

/* The name answers of record 0020 carry a UTF-16 RDC stem after the
 * header. The gateway takes the same stem in single-byte form. */
static BOOL bandwidth_name(const HUB_IO *io, DWORD handle, DWORD port,
                           BANDWIDTH_WALK *walk)
{
    DWORD size;
    unsigned int i, offset = port ? 8 : 4;
    BYTE *name = walk->name;

    size = hub_control(io, handle, port ? HUB_CHILD_NAME : ROOT_HUB_NAME,
                       port ? &port : NULL, port ? sizeof(port) : 0,
                       name, sizeof(walk->name));
    for (i = 0; i < NAME_CHARS && offset + 1 < size; ++i, offset += 2) {
        if (name[offset + 1])
            return FALSE;
        walk->link[i] = name[offset];
        if (!walk->link[i])
            return i != 0;
    }
    return FALSE;
}

static unsigned int bandwidth_percent(const BYTE *conn, DWORD bytes)
{
    RDCU_PERF_BW bw = {{0}, 0};
    DWORD speed, total, bits;
    unsigned int i;
    const BYTE *pipe = conn + CONN_BYTES;

    speed = RdcuPerfWin9xBusSpeed(conn[23]);
    for (i = 0; i < MAX_PIPES && i < conn[27] &&
                bytes >= CONN_BYTES + (i + 1) * PIPE_BYTES;
         ++i, pipe += PIPE_BYTES) {
        RdcuPerfAddPipe(&bw, speed, pipe[3] & 3, pipe[4] | ((pipe[5] & 7) << 8),
                       (pipe[5] >> 3) & 3, 0, pipe[6], 0);
    }
    /* Use the full-speed frame budget for low/full speed and the
     * controller reference budget for faster devices (record 0095). */
    total = RdcuPerfTt(speed);
    if (!total)
        total = RDCU_PERF_TOTAL;
    RdcuPerfCap(&bw, total);
    bits = bw.Iso;
    for (i = 0; i < RDCU_PERF_PERIODS; ++i)
        bits += bw.Interrupt[i];
    return bits ? (unsigned int)((bits * 100UL + total - 1) / total) : 0;
}

static BOOL bandwidth_hub(HWND hwnd, const HUB_IO *io, BANDWIDTH_WALK *walk,
                          unsigned int tier, unsigned int path_end)
{
    char row[76];
    BYTE hub[NODE_BYTES];
    DWORD handle, bytes;
    unsigned int port, count, pct, end;
    BOOL complete = TRUE;

    handle = hub_open(io, walk->link);
    if (handle == INVALID_32_HANDLE)
        return FALSE;
    count = hub_port_count(io, handle, hub);
    if (!count)
        complete = FALSE;
    for (port = 1; port <= count; ++port) {
        bytes = hub_connection(io, handle, port, walk->conn);
        if (bytes < CONN_BYTES) {
            complete = FALSE;
            continue;
        }
        if (walk->conn[31] != 1)
            continue;
        if (walk->conn[27] > (bytes - CONN_BYTES) / PIPE_BYTES)
            complete = FALSE;
        end = path_end + wsprintf(walk->path + path_end, path_end ? ".%u" : "%u", port);
        pct = bandwidth_percent(walk->conn, bytes);
        if (pct) {
            wsprintf(row, "Port %s  %04X:%04X  %u%%", (LPCSTR)walk->path,
                     (UINT)(walk->conn[12] | ((UINT)walk->conn[13] << 8)),
                     (UINT)(walk->conn[14] | ((UINT)walk->conn[15] << 8)), pct);
            SendDlgItemMessage(hwnd, ID_BANDWIDTH, LB_ADDSTRING, 0, (LPARAM)(LPSTR)row);
            ++walk->rows;
        }
        if (walk->conn[24] && (tier == MAX_HUB_TIERS ||
            !bandwidth_name(io, handle, port, walk) ||
            !bandwidth_hub(hwnd, io, walk, tier + 1, end)))
            complete = FALSE;
    }
    io->call(1UL, 0UL, io->close, handle);
    return complete;
}

static void show_bandwidth(HWND hwnd, LPCSTR link)
{
    BANDWIDTH_WALK walk;
    HUB_IO io;
    DWORD handle;
    BOOL found = FALSE;

    if (!*link)
        return;
    if (hub_io_start(&io)) {
        handle = hub_open(&io, link);
        if (handle != INVALID_32_HANDLE) {
            found = bandwidth_name(&io, handle, 0, &walk);
            io.call(1UL, 0UL, io.close, handle);
        }
        if (found) {
            walk.rows = 0;
            if (!bandwidth_hub(hwnd, &io, &walk, 1, 0))
                SetDlgItemText(hwnd, ID_BW_STATUS, "Bandwidth information is incomplete.");
            else if (!walk.rows)
                SetDlgItemText(hwnd, ID_BW_STATUS, "No open periodic pipes.");
            else
                SetDlgItemText(hwnd, ID_BW_STATUS, "Periodic USB bandwidth (estimated)");
        }
    }
    if (io.module)
        io.unload(io.module);
}

static void hub_ports(HWND hwnd, const HUB_IO *io, DWORD handle, unsigned int count)
{
    DWORD port;
    BYTE conn[CONN_BYTES + MAX_PIPES * PIPE_BYTES];
    char row[80];
    int ma;

    for (port = 1; port <= count; ++port) {
        if (hub_connection(io, handle, port, conn) < CONN_BYTES) {
            wsprintf(row, "Port %u: status unavailable", (UINT)port);
        } else if (conn[31] == 0) {
            wsprintf(row, "Port %u: empty", (UINT)port);
        } else if (conn[31] != 1) {
            wsprintf(row, "Port %u: connection failed", (UINT)port);
        } else {
            ma = conn[22] ? port_current(io, handle, port, conn[22], conn[21], conn[23]) : -1;
            if (ma < 0)
                wsprintf(row, "Port %u: connected, current unavailable", (UINT)port);
            else
                wsprintf(row, "Port %u: connected, %u mA requested", (UINT)port, (UINT)ma);
        }
        SendDlgItemMessage(hwnd, ID_PORTS, LB_ADDSTRING, 0, (LPARAM)(LPSTR)row);
    }
}

static BOOL FAR PASCAL __loadds power_dialog(HWND hwnd, UINT message,
                                               WPARAM wp, LPARAM lp)
{
    PAGE_DATA FAR *data;
    HUB_IO io;
    DWORD handle;
    UINT count;
    BYTE hub[NODE_BYTES];
    char text[80];

    (void)wp;
    if (message != WM_INITDIALOG)
        return FALSE;
    data = (PAGE_DATA FAR *)((LPPROPSHEETPAGE)lp)->lParam;
    io.module = 0;
    if (data->link[0] && hub_io_start(&io)) {
        handle = hub_open(&io, data->link);
        if (handle != INVALID_32_HANDLE) {
            count = hub_port_count(&io, handle, hub);
            if (count) {
                wsprintf(text, "%s-powered hub, %u port(s)",
                         (LPCSTR)(hub[75] ? "Bus" : "Self"), count);
                SetDlgItemText(hwnd, ID_STATUS, text);
                hub_ports(hwnd, &io, handle, count);
            }
            io.call(1UL, 0UL, io.close, handle);
        }
    }
    if (io.module)
        io.unload(io.module);
    return TRUE;
}

static BOOL add_page(LPDEVICE_INFO device, LPFNADDPROPSHEETPAGE add, LPARAM cookie,
                     UINT template, PAGE_DIALOG dialog)
{
    HGLOBAL memory;
    PAGE_DATA FAR *data;
    PROPSHEETPAGE page;
    HPROPSHEETPAGE handle;
    HKEY hardware;
    DWORD type;
    DWORD bytes;

    if (!device || !device->dnDevnode || !add)
        return TRUE;
    memory = GlobalAlloc(GPTR, sizeof(*data));
    if (!memory)
        return TRUE;
    data = (PAGE_DATA FAR *)GlobalLock(memory);
    if (!data) {
        GlobalFree(memory);
        return TRUE;
    }
    data->memory = memory;
    if (template == ID_ADVANCED) {
        if (DiOpenDevRegKey(device, &data->key, DIREG_DRV) != 0) {
            free_page(data);
            return TRUE;
        }
    }
    if (DiOpenDevRegKey(device, &hardware, DIREG_DEV) == 0) {
        bytes = sizeof(data->link);
        if (SURegQueryValueEx(hardware, "SymbolicName", NULL, &type,
                              data->link, &bytes) != 0 || type != REG_SZ ||
            !bytes || bytes > sizeof(data->link) || data->link[bytes - 1] != 0)
            data->link[0] = 0;
        SURegCloseKey(hardware);
    }
    memset(&page, 0, sizeof(page));
    page.dwSize = sizeof(page);
    page.dwFlags = PSP_USECALLBACK;
    page.hInstance = instance;
    page.pszTemplate = MAKEINTRESOURCE(template);
    page.pfnDlgProc = dialog;
    page.lParam = (LPARAM)data;
    page.pfnCallback = page_notify;
    handle = CreatePropertySheetPage(&page);
    if (!handle)
        free_page(data);
    else if (!add(handle, cookie))
        DestroyPropertySheetPage(handle);
    return TRUE;
}

BOOL FAR PASCAL __export __loadds ControllerPage(LPDEVICE_INFO device,
                                                  LPFNADDPROPSHEETPAGE add, LPARAM cookie)
{
    return add_page(device, add, cookie, ID_ADVANCED, advanced_dialog);
}

BOOL FAR PASCAL __export __loadds HubPage(LPDEVICE_INFO device,
                                           LPFNADDPROPSHEETPAGE add, LPARAM cookie)
{
    return add_page(device, add, cookie, ID_POWER, power_dialog);
}
