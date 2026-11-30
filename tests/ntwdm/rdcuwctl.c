/*
 * rdcuwctl.exe - the test program of the shim below on Windows NT 3.1 to 4.0
 * (docs/design/0013-nt-wdm-shim-below.md, section 13): reads the test
 * driver rdcuwtst.sys and the shim's control device. Test code only; no C
 * run time; one binary for Windows 98 SE and NT 3.1 to 4.0.
 *
 *   rdcuwctl log              the test driver's log (\\.\RdcuWtst0)
 *   rdcuwctl ilog NAME        the same through its device interface, NAME
 *                             the interface's name after \DosDevices\
 *   rdcuwctl refuse 0|1       the test driver fails the next query-remove
 *   rdcuwctl selftest [seh]   the test driver runs its self-tests again,
 *                             with seh a structured exception as well
 *   rdcuwctl resident [N]     the test driver told the system runs on N
 *                             processors; above 1, or N missing, it keeps
 *                             itself loaded until shutdown
 *   rdcuwctl slog             the shim's log (\\.\RdcUsbWdm)
 *   rdcuwctl state            the shim's counts
 *   rdcuwctl plug ID...       the shim makes a test device with these
 *                             hardware identifiers (test build)
 *   rdcuwctl unplug N [q]     the shim removes test device N, with q as an
 *                             orderly removal (test build)
 *   rdcuwctl stress N         as cycles, the test driver asked for 8 device
 *                             power requests and a wait or wake request,
 *                             each held 300 ms, just before each removal
 *                             (test build)
 *   rdcuwctl cycles N         N test devices ROOT\RDCUWTST plugged and
 *                             removed in turn, the removals alternating
 *                             orderly and without warning (test build);
 *                             one line per failure and a count
 *   rdcuwctl cmq ID           Windows 98: the device instance ID through the
 *                             configuration manager, query-remove and remove
 *   rdcuwctl cmr ID           Windows 98: remove, with no query
 *   rdcuwctl cmenum           Windows 98: the root enumerated again
 *   rdcuwctl regsz KEY NAME DATA   a REG_SZ value under HKLM\KEY, the key
 *                             made where missing (NT 3.x has no .reg import)
 *   rdcuwctl regdw KEY NAME N      a REG_DWORD value, N in decimal
 *
 * Each step writes one line to standard output, "WCTL <step> <result>
 * <hex>", the result "ok" or "err" with the Win32 error or the status; the
 * logs are written after it as they are. The configuration manager's calls
 * are found at run time in cfgmgr32.dll, so the program loads on NT 3.1,
 * which has none.
 *
 * Copyright (c) 2026 Retro Driver Consortium
 */

#include <windows.h>
#include "rdcuwt.h"
#include "rdcuwioc.h"

static HANDLE Out;

static void Put(const char *s)
{
    DWORD n = 0, w;
    while (s[n]) n++;
    WriteFile(Out, s, n, &w, NULL);
}

static void PutHex(DWORD v)
{
    char b[9];
    int i;
    for (i = 7; i >= 0; i--) { b[i] = "0123456789ABCDEF"[v & 15]; v >>= 4; }
    b[8] = 0;
    Put(b);
}

static void Line(const char *step, int ok, DWORD v)
{
    Put("WCTL ");
    Put(step);
    Put(ok ? " ok " : " err ");
    PutHex(v);
    Put("\r\n");
}

static HANDLE OpenDev(const char *name)
{
    return CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
}

static int Ioctl(const char *name, const char *step, DWORD code, void *in, DWORD inLen,
    void *out, DWORD outLen, DWORD *got)
{
    HANDLE h = OpenDev(name);
    BOOL ok;
    *got = 0;
    if (h == INVALID_HANDLE_VALUE) { Line(step, 0, GetLastError()); return 0; }
    ok = DeviceIoControl(h, code, in, inLen, out, outLen, got, NULL);
    if (!ok) Line(step, 0, GetLastError());
    CloseHandle(h);
    return ok ? 1 : 0;
}

static char Buf[65536];

static void DumpLog(const char *name, const char *step, DWORD code)
{
    DWORD got, w;
    if (Ioctl(name, step, code, NULL, 0, Buf, sizeof(Buf), &got)) {
        Line(step, 1, got);
        WriteFile(Out, Buf, got, &w, NULL);
    }
}

/* The command line split in place into words; the program's name is the
   first. */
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

static int Same(const char *a, const char *b)
{
    while (*a && *b) {
        char x = *a++, y = *b++;
        if (x >= 'A' && x <= 'Z') x = (char)(x + 32);
        if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
        if (x != y) return 0;
    }
    return *a == *b;
}

static DWORD Num(const char *s)
{
    DWORD v = 0;
    while (*s >= '0' && *s <= '9') v = v * 10 + (DWORD)(*s++ - '0');
    return v;
}

typedef DWORD (WINAPI *CM_LOCATE)(DWORD *, char *, ULONG);
typedef DWORD (WINAPI *CM_DN)(DWORD, ULONG);

static int CmDo(const char *what, char *id)
{
    HMODULE m = LoadLibraryA("cfgmgr32.dll");
    CM_LOCATE loc;
    CM_DN qr, rm, en;
    DWORD dn = 0, r;
    if (m == NULL) { Line("cm-load", 0, GetLastError()); return 1; }
    loc = (CM_LOCATE)GetProcAddress(m, "CM_Locate_DevNodeA");
    qr = (CM_DN)GetProcAddress(m, "CM_Query_Remove_SubTree");
    rm = (CM_DN)GetProcAddress(m, "CM_Remove_SubTree");
    en = (CM_DN)GetProcAddress(m, "CM_Reenumerate_DevNode");
    if (loc == NULL) { Line("cm-proc", 0, GetLastError()); return 1; }
    r = loc(&dn, Same(what, "cmenum") ? NULL : id, 0);
    Line("cm-locate", r == 0, r);
    if (r != 0) return 1;
    if (Same(what, "cmenum")) {
        if (en == NULL) { Line("cm-reenumerate", 0, 0xFFFFFFFF); return 1; }
        r = en(dn, 0);
        Line("cm-reenumerate", r == 0, r);
        return r != 0;
    }
    if (Same(what, "cmq")) {
        if (qr == NULL) { Line("cm-query-remove", 0, 0xFFFFFFFF); return 1; }
        r = qr(dn, 1 /* CM_QUERY_REMOVE_UI_NOT_OK */);
        Line("cm-query-remove", r == 0, r);
        if (r != 0) return 1;
    }
    if (rm == NULL) { Line("cm-remove", 0, 0xFFFFFFFF); return 1; }
    r = rm(dn, 1 /* CM_REMOVE_UI_NOT_OK */);
    Line("cm-remove", r == 0, r);
    return r != 0;
}

/* A value under HKEY_LOCAL_MACHINE\Key, the key made where missing. */
static void RegSet(const char *key, const char *name, DWORD type, const void *data, DWORD bytes)
{
    HKEY k;
    DWORD disp, r;
    r = (DWORD)RegCreateKeyExA(HKEY_LOCAL_MACHINE, key, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, &disp);
    if (r != 0) { Line("reg-key", 0, r); return; }
    r = (DWORD)RegSetValueExA(k, name, 0, type, (const BYTE *)data, bytes);
    Line("reg-set", r == 0, r);
    RegCloseKey(k);
}

static RDCUW_PLUG_IN PlugIn;

/* N plug and unplug cycles; NT 3.1's command interpreter has no
   arithmetic to loop with. */
static void Cycles(DWORD n, DWORD poreq)
{
    static const char id[] = "ROOT\\RDCUWTST";
    RDCUW_RESULT res;
    RDCUW_UNPLUG_IN u;
    DWORD i, k, got, bad = 0;
    for (i = 0; i < n; i++) {
        for (k = 0; k < RDCUW_IDS_MAX; k++) PlugIn.Ids[k] = 0;
        for (k = 0; id[k]; k++) PlugIn.Ids[k] = id[k];
        if (!Ioctl(RDCUW_DOS_NAME_A, "cycle-plug", IOCTL_RDCUW_PLUG, &PlugIn, sizeof(PlugIn), &res, sizeof(res), &got) || res.Status < 0) {
            Line("cycle-plug", 0, (DWORD)res.Status);
            bad++;
            continue;
        }
        if (poreq) {
            /* The device just plugged, through its own interface, whose
               number is the shim's device number plus one: the test
               driver's own name can belong to another of its devices. */
            static char path[80];
            static const char guid[] = "#{5c1d7a2e-3b9f-4e61-9a0d-52f4c3b8e901}";
            DWORD c = poreq, v = res.Number + 1, n;
            int b;
            path[0] = '\\'; path[1] = '\\'; path[2] = '.'; path[3] = '\\';
            for (b = 15, n = 4; b >= 0; b--) path[n++] = "0123456789abcdef"[b < 8 ? (v >> (b * 4)) & 15 : 0];
            for (k = 0; guid[k]; k++) path[n++] = guid[k];
            path[n] = 0;
            if (!Ioctl(path, "stress-poreq", IOCTL_RDCUWT_POREQ, &c, sizeof(c), NULL, 0, &got)) bad++;
            if (!Ioctl(path, "stress-wake", IOCTL_RDCUWT_WAKE, NULL, 0, NULL, 0, &got)) bad++;
        }
        u.Number = res.Number;
        u.Flags = (i & 1) ? 0 : RDCUW_UNPLUG_ORDERLY;
        if (!Ioctl(RDCUW_DOS_NAME_A, "cycle-unplug", IOCTL_RDCUW_UNPLUG, &u, sizeof(u), &res, sizeof(res), &got) || res.Status < 0 || res.Number != 1) {
            Line("cycle-unplug", 0, (DWORD)res.Status);
            bad++;
        }
    }
    Line("cycles-done", 1, n);
    Line("cycles-failed", bad == 0, bad);
}

int mainCRTStartup(void)
{
    char *argv[16];
    int argc, i;
    DWORD got, v;
    RDCUW_RESULT res;

    Out = GetStdHandle(STD_OUTPUT_HANDLE);
    argc = Split(GetCommandLineA(), argv, 16);
    if (argc < 2) {
        Put("usage: rdcuwctl log|ilog NAME|refuse 0|1|selftest [seh]|resident [N]|slog|state|plug ID...|unplug N [q]|cycles N|stress N|cmq ID|cmr ID|cmenum|regsz K N D|regdw K N V\r\n");
        ExitProcess(2);
    }
    if (Same(argv[1], "log")) {
        DumpLog(RDCUWT_DOS_NAME_A, "log", IOCTL_RDCUWT_GET_LOG);
    } else if (Same(argv[1], "ilog") && argc > 2) {
        static char path[300];
        DWORD n = 4, k = 0;
        path[0] = '\\'; path[1] = '\\'; path[2] = '.'; path[3] = '\\';
        while (argv[2][k] && n < sizeof(path) - 1) path[n++] = argv[2][k++];
        path[n] = 0;
        DumpLog(path, "ilog", IOCTL_RDCUWT_GET_LOG);
    } else if (Same(argv[1], "refuse") && argc > 2) {
        v = Num(argv[2]);
        if (Ioctl(RDCUWT_DOS_NAME_A, "refuse", IOCTL_RDCUWT_REFUSE, &v, sizeof(v), NULL, 0, &got)) Line("refuse", 1, v);
    } else if (Same(argv[1], "selftest")) {
        v = (argc > 2 && Same(argv[2], "seh")) ? 1 : 0;
        if (Ioctl(RDCUWT_DOS_NAME_A, "selftest", IOCTL_RDCUWT_SELFTEST, &v, sizeof(v), NULL, 0, &got)) Line("selftest", 1, v);
    } else if (Same(argv[1], "resident")) {
        v = argc > 2 ? Num(argv[2]) : 0;
        if (Ioctl(RDCUWT_DOS_NAME_A, "resident", IOCTL_RDCUWT_RESIDENT, &v, sizeof(v), NULL, 0, &got)) Line("resident", 1, v);
    } else if (Same(argv[1], "slog")) {
        DumpLog(RDCUW_DOS_NAME_A, "slog", IOCTL_RDCUW_GET_LOG);
    } else if (Same(argv[1], "state")) {
        RDCUW_STATE s;
        if (Ioctl(RDCUW_DOS_NAME_A, "state", IOCTL_RDCUW_STATE, NULL, 0, &s, sizeof(s), &got)) {
            Line("state-poolbytes", 1, s.PoolBytes);
            Line("state-poolblocks", 1, s.PoolBlocks);
            Line("state-drivers", 1, s.Drivers);
            Line("state-devices", 1, s.Devices);
            Line("state-pnpsent", 1, s.PnpSent);
            Line("state-powersent", 1, s.PowerSent);
            Line("state-refused", 1, s.Refused);
            Line("state-testbuild", 1, s.TestBuild);
        }
    } else if (Same(argv[1], "plug") && argc > 2) {
        DWORD n = 0;
        for (i = 2; i < argc; i++) {
            char *p = argv[i];
            if (p[0] == '/' && p[1] == 'c' && p[2] == 0) {     /* compatible identifiers follow */
                if (n < RDCUW_IDS_MAX) PlugIn.Ids[n++] = 0;
                continue;
            }
            while (*p && n < RDCUW_IDS_MAX - 3) PlugIn.Ids[n++] = *p++;
            PlugIn.Ids[n++] = 0;
        }
        PlugIn.Ids[n++] = 0;
        PlugIn.Ids[n++] = 0;
        if (Ioctl(RDCUW_DOS_NAME_A, "plug", IOCTL_RDCUW_PLUG, &PlugIn, sizeof(PlugIn), &res, sizeof(res), &got)) {
            Line("plug-status", res.Status >= 0, (DWORD)res.Status);
            Line("plug-number", 1, res.Number);
        }
    } else if (Same(argv[1], "unplug") && argc > 2) {
        RDCUW_UNPLUG_IN u;
        u.Number = Num(argv[2]);
        u.Flags = (argc > 3 && Same(argv[3], "q")) ? RDCUW_UNPLUG_ORDERLY : 0;
        if (Ioctl(RDCUW_DOS_NAME_A, "unplug", IOCTL_RDCUW_UNPLUG, &u, sizeof(u), &res, sizeof(res), &got)) {
            Line("unplug-status", res.Status >= 0, (DWORD)res.Status);
            Line("unplug-removed", 1, res.Number);
        }
    } else if (Same(argv[1], "cycles") && argc > 2) {
        Cycles(Num(argv[2]), 0);
    } else if (Same(argv[1], "stress") && argc > 2) {
        Cycles(Num(argv[2]), 8);
    } else if ((Same(argv[1], "cmq") || Same(argv[1], "cmr")) && argc > 2) {
        ExitProcess(CmDo(argv[1], argv[2]));
    } else if (Same(argv[1], "regsz") && argc > 4) {
        DWORD n = 0;
        while (argv[4][n]) n++;
        RegSet(argv[2], argv[3], REG_SZ, argv[4], n + 1);
    } else if (Same(argv[1], "regdw") && argc > 4) {
        v = Num(argv[4]);
        RegSet(argv[2], argv[3], REG_DWORD, &v, sizeof(v));
    } else if (Same(argv[1], "cmenum")) {
        ExitProcess(CmDo(argv[1], NULL));
    } else {
        Put("rdcuwctl: unknown command\r\n");
        ExitProcess(2);
    }
    ExitProcess(0);
    return 0;
}
