/*
 * rdcu_tr_wcmw.h - the USB Tree on Windows NT 3.1 to 4.0 and Windows 95,
 * the half that calls Windows (design record 0065, sections 3 to 5): the
 * configuration manager's routines answered from rdc-winwdm's list of the
 * devices it hosts (rdcu_tr_wcm.c), the doors opened through WINWDM.386's
 * gateway on Windows 95, and the one wrapper every DeviceIoControl of
 * src/tree goes through, and the names the oldest systems lack. Include it
 * after every system header, as the last include.
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef RDCU_TR_WCMW_H
#define RDCU_TR_WCMW_H

#include <windows.h>

/* The systems this file serves: NT before 5.0 and Windows 95 (4.0, not
 * NT), by the version the Tree reads at its start. Sets what the rest
 * reads; returns 1 there. */
int tr_wcm_setup(int nt, DWORD major, DWORD minor);
/* 1 after tr_wcm_setup said so. */
int tr_wcm_on(void);
/* 1 on Windows 95, where the doors are behind the gateway. */
int tr_wcm_on95(void);

/* The configuration manager's routines, with cfgmgr32.dll's signatures as
 * rdcutree.c's PFN_CM_* name them. */
DWORD WINAPI tr_wcm_locate(DWORD *dn, char *id, ULONG flags);
DWORD WINAPI tr_wcm_child(DWORD *out, DWORD dn, ULONG flags);
DWORD WINAPI tr_wcm_sibling(DWORD *out, DWORD dn, ULONG flags);
DWORD WINAPI tr_wcm_parent(DWORD *out, DWORD dn, ULONG flags);
DWORD WINAPI tr_wcm_device_id(DWORD dn, char *buf, ULONG len, ULONG flags);
DWORD WINAPI tr_wcm_status_of(ULONG *status, ULONG *problem, DWORD dn,
                              ULONG flags);
DWORD WINAPI tr_wcm_property(DWORD dn, ULONG prop, ULONG *type, void *buf,
                             ULONG *len, ULONG flags);
DWORD WINAPI tr_wcm_list_size(PULONG len, PCSTR id, ULONG flags);
DWORD WINAPI tr_wcm_list(PCSTR id, PCHAR buf, ULONG len, ULONG flags);
DWORD WINAPI tr_wcm_query_remove(DWORD dn, ULONG flags);
DWORD WINAPI tr_wcm_remove(DWORD dn, ULONG flags);
DWORD WINAPI tr_wcm_eject(DWORD dn, PULONG veto, LPSTR name, ULONG len,
                          ULONG flags);
DWORD WINAPI tr_wcm_query_and_remove(DWORD dn, PULONG veto, LPWSTR name,
                                     ULONG len, ULONG flags);
/* The devnode whose driver key key is, on NT: 1 with its handle in *dn, 0
 * when no node or more than one node has that key among its forms; -1
 * where the Tree's own comparison holds (Windows 95, or not set up). */
int tr_wcm_driver_owner(const char *key, DWORD *dn);
/* 0 when the last reading of rdc-winwdm's list was not whole (cut, a
 * line or record not read, a node given no handle); 1 otherwise. */
int tr_wcm_whole(void);

/* A door: path as CreateFileA takes it, or a bare name; tried as the
 * Tree does, then on Windows 95 through \\.\WDMKIT's WK_GATE_OPEN with the
 * same name. INVALID_HANDLE_VALUE when neither opens. */
HANDLE tr_door_open(const char *path, DWORD access, DWORD share);

/* DeviceIoControl, and on Windows 95 first a write of each page of the
 * output range and of *got with the bytes they hold, so that the gateway
 * never meets a page still shared copy-on-write (record 0065, section 3). */
BOOL tr_door_ioctl(HANDLE h, DWORD code, LPVOID in, DWORD inN, LPVOID out,
                   DWORD outN, LPDWORD got, LPOVERLAPPED ov);

/* The names NT 3.5 and NT 3.1 do not export, looked up at run time, each
 * with what the system has where it is missing (record 0065, section 7). */
/* The shell's, declared where the includer has the shell's headers. */
#ifdef _INC_SHELLAPI
BOOL tr_shell_notify_icon(DWORD msg, PNOTIFYICONDATAA data);
BOOL tr_shell_execute_ex(SHELLEXECUTEINFOA *info);
#ifndef RDCU_TR_WCMW_SELF
#define Shell_NotifyIconA tr_shell_notify_icon
#define ShellExecuteExA tr_shell_execute_ex
#endif
#endif
#ifdef _SHLOBJ_H_
LPITEMIDLIST tr_sh_browse_for_folder(LPBROWSEINFOA info);
BOOL tr_sh_get_path(LPCITEMIDLIST list, LPSTR path);
HRESULT tr_sh_get_malloc(LPMALLOC *out);
#ifndef RDCU_TR_WCMW_SELF
#ifdef RDCU_TREE_EARLY
int tr_shell_has_folder_picker(void);
#endif

#define SHBrowseForFolderA tr_sh_browse_for_folder
#define SHGetPathFromIDListA tr_sh_get_path
#define SHGetMalloc tr_sh_get_malloc
#endif
#endif
int tr_set_window_rgn(HWND wnd, HRGN rgn, BOOL redraw);
BOOL tr_draw_frame_control(HDC dc, LPRECT rc, UINT type, UINT state);
BOOL tr_draw_icon_ex(HDC dc, int x, int y, HICON icon, int cx, int cy,
                     UINT step, HBRUSH brush, UINT flags);
HWND tr_find_window_ex(HWND parent, HWND after, LPCSTR cls, LPCSTR title);
HANDLE tr_load_image(HINSTANCE inst, LPCSTR name, UINT type, int cx, int cy,
                     UINT flags);
BOOL tr_set_menu_default_item(HMENU menu, UINT item, UINT byPos);
DWORD tr_get_short_path_name(LPCSTR path, LPSTR out, DWORD cap);
BOOL tr_get_version_ex(LPOSVERSIONINFOA info);
int tr_lcmap_string(LCID lcid, DWORD flags, LPCSTR src, int n, LPSTR dst,
                    int cap);

#ifndef RDCU_TR_WCMW_SELF
#define DeviceIoControl tr_door_ioctl
#define SetWindowRgn tr_set_window_rgn
#define DrawFrameControl tr_draw_frame_control
#define DrawIconEx tr_draw_icon_ex
#define FindWindowExA tr_find_window_ex
#define LoadImageA tr_load_image
#define SetMenuDefaultItem tr_set_menu_default_item
#define GetShortPathNameA tr_get_short_path_name
#define GetVersionExA tr_get_version_ex
#define LCMapStringA tr_lcmap_string
#endif

#endif /* RDCU_TR_WCMW_H */
