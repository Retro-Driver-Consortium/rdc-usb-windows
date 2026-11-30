/*
 * wt98ctl.exe - Windows 98: the WDM shim's test driver rdcuwtst.sys asked
 * for device power requests and its device removed while they are held,
 * through the configuration manager, as rdcuwctl stress does on NT through
 * the shim (docs/testing/ntwdm-win98-reference.md). Test code only; no C
 * run time; built by build-wt98ctl.cmd.
 *
 *   wt98ctl poreq N           the test driver asks N device power requests
 *                             (IOCTL_RDCUWT_POREQ) and holds each 300 ms
 *   wt98ctl stress N ID P     N cycles: P power requests asked (0 for none),
 *                             the device instance ID removed at once, the
 *                             removals alternating orderly (query-remove,
 *                             remove) and without warning (remove alone),
 *                             the root enumerated again and the device
 *                             waited for (10 s); one line per failure and
 *                             a count
 *
 * Each step writes "WCTL <step> <result> <hex>" to standard output, as
 * rdcuwctl.exe does.
 *
 * Copyright (c) 2026 Retro Driver Consortium
 */

#include <windows.h>
#include "rdcuwt.h"

typedef DWORD (WINAPI *CM_LOCATE)(DWORD *, char *, ULONG);
typedef DWORD (WINAPI *CM_DN)(DWORD, ULONG);

static HANDLE Out;
static CM_LOCATE Loc;
static CM_DN Qr, Rm, En;

static void Put(const char *s)
{
    DWORD n = 0, w;
    while (s[n]) n++;
    WriteFile(Out, s, n, &w, NULL);
}

static void Line(const char *step, int ok, DWORD v)
{
    char b[9];
    int i;
    for (i = 7; i >= 0; i--) { b[i] = "0123456789ABCDEF"[v & 15]; v >>= 4; }
    b[8] = 0;
    Put("WCTL ");
    Put(step);
    Put(ok ? " ok " : " err ");
    Put(b);
    Put("\r\n");
}

static int Same(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static DWORD Num(const char *s)
{
    DWORD v = 0;
    while (*s >= '0' && *s <= '9') v = v * 10 + (DWORD)(*s++ - '0');
    return v;
}

static int Split(char *p, char **argv, int max)
{
    int n = 0;
    while (*p && n < max) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        if (*p == '"') {
            argv[n++] = ++p;
            while (*p && *p != '"') p++;
        } else {
            argv[n++] = p;
            while (*p && *p != ' ' && *p != '\t') p++;
        }
        if (*p) *p++ = 0;
    }
    return n;
}

/* The power requests asked; 0 when the device could not be opened. */
static int PoReq(DWORD count, int quiet)
{
    HANDLE h = CreateFileA(RDCUWT_DOS_NAME_A, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    DWORD got = 0;
    BOOL ok;
    if (h == INVALID_HANDLE_VALUE) { Line("poreq-open", 0, GetLastError()); return 0; }
    ok = DeviceIoControl(h, IOCTL_RDCUWT_POREQ, &count, sizeof(count), NULL, 0, &got, NULL);
    if (!ok) Line("poreq", 0, GetLastError());
    else if (!quiet) Line("poreq", 1, count);
    CloseHandle(h);
    return ok ? 1 : 0;
}

static int CmLoad(void)
{
    HMODULE m = LoadLibraryA("cfgmgr32.dll");
    if (m == NULL) { Line("cm-load", 0, GetLastError()); return 0; }
    Loc = (CM_LOCATE)GetProcAddress(m, "CM_Locate_DevNodeA");
    Qr = (CM_DN)GetProcAddress(m, "CM_Query_Remove_SubTree");
    Rm = (CM_DN)GetProcAddress(m, "CM_Remove_SubTree");
    En = (CM_DN)GetProcAddress(m, "CM_Reenumerate_DevNode");
    if (!Loc || !Qr || !Rm || !En) { Line("cm-proc", 0, GetLastError()); return 0; }
    return 1;
}

/* The device's own name answers again after the root's enumeration. */
static int WaitDevice(void)
{
    int i;
    for (i = 0; i < 100; i++) {
        HANDLE h = CreateFileA(RDCUWT_DOS_NAME_A, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return 1; }
        Sleep(100);
    }
    return 0;
}

static void Stress(DWORD n, char *id, DWORD count)
{
    DWORD i, dn, root, r, bad = 0, asked = 0;
    for (i = 0; i < n; i++) {
        if (count && PoReq(count, 1)) asked += count;
        r = Loc(&dn, id, 0);
        if (r != 0) { Line("stress-locate", 0, r); bad++; break; }
        if ((i & 1) == 0) {
            r = Qr(dn, 1 /* CM_QUERY_REMOVE_UI_NOT_OK */);
            if (r != 0) { Line("stress-query-remove", 0, r); bad++; }
        }
        r = Rm(dn, 1 /* CM_REMOVE_UI_NOT_OK */);
        if (r != 0) { Line("stress-remove", 0, r); bad++; }
        r = Loc(&root, NULL, 0);
        if (r == 0) r = En(root, 0);
        if (r != 0) { Line("stress-reenumerate", 0, r); bad++; }
        if (!WaitDevice()) { Line("stress-device-back", 0, i); bad++; break; }
    }
    Line("stress-cycles", 1, i);
    Line("stress-poreq-asked", 1, asked);
    Line("stress-failed", bad == 0, bad);
}

int mainCRTStartup(void)
{
    char *argv[8];
    int argc;

    Out = GetStdHandle(STD_OUTPUT_HANDLE);
    argc = Split(GetCommandLineA(), argv, 8);
    if (argc > 2 && Same(argv[1], "poreq")) {
        ExitProcess(PoReq(Num(argv[2]), 0) ? 0 : 1);
    } else if (argc > 4 && Same(argv[1], "stress")) {
        if (!CmLoad()) ExitProcess(1);
        Stress(Num(argv[2]), argv[3], Num(argv[4]));
        ExitProcess(0);
    }
    Put("usage: wt98ctl poreq N|stress N ID P\r\n");
    ExitProcess(2);
    return 0;
}
